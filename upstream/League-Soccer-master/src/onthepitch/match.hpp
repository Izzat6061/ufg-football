#include "mobiletraining.hpp"
// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#ifndef _HPP_MATCH
#define _HPP_MATCH

#include <algorithm>
#include <fstream>
#include <iostream>
#include <memory>
#include <atomic>
#include <mutex>
#include "periodclock.hpp"
#include "broadcastcamera.hpp" // UFG_DYNAMIC_WIDE_INCLUDE
#include "mobilegoalcelebration.hpp"
#include "careercamera.hpp"
#include "mobilepowerplay.hpp"
#include "mobilecareer.hpp"
#include "mobiletrailer.hpp"
#include "mobilematchintro.hpp"
#include "cpuprofile.hpp"
#include <map>
#include <set>

#include "../data/matchdata.hpp"
#include "../menu/ingame/playerhud.hpp"
#include "../menu/ingame/radar.hpp"
#include "../menu/ingame/scoreboard.hpp"
#include "../menu/ingame/statsoverlay.hpp"
#include "../menu/ingame/tacticsdebug.hpp"
#include "../menu/menutask.hpp"
#include "AIsupport/mentalimage.hpp"
#include "ball.hpp"
#include "base/circular_buffer.hpp"
#include "framework/scheduler.hpp"
#include "officials.hpp"
#include "player/humanoid/animcollection.hpp"
#include "referee.hpp"
#include "scene/objects/audioreceiver.hpp"
#include "scene/objects/camera.hpp"
#include "scene/objects/light.hpp"
#include "scene/objects/sound.hpp"
#include "team.hpp"
#include "types/command.hpp"
#include "types/lockable.hpp"
#include "types/messagequeue.hpp"
#include "utils/gui2/widgets/caption.hpp"

struct ReplaySpatialFrame {
  unsigned long frameTime_ms;
  Vector3 position;
  Quaternion orientation;
};

struct ReplayBallTouchesNetFrame {
  unsigned long frameTime_ms;
  bool ballTouchesNet;
};

struct ReplaySpatial {
  ReplaySpatial(int frameCount) {
    frames = blunted::circular_buffer<ReplaySpatialFrame>(frameCount);
  }
  boost::intrusive_ptr<Spatial> spatial;
  blunted::circular_buffer<ReplaySpatialFrame> frames;
};

struct PlayerBounce {
  Player* opp;
  float force;
};

struct ReplayState {
  ReplayState() { dirty = false; }
  bool dirty;
  unsigned long viewTime_ms;
  int cam;
  float modifierValue;
};

/*
struct MissingAnim {

  MissingAnim() {
    timesMissed = 1;
    angleDifference = 0.0f;
  }

  bool operator == (const MissingAnim &comp) const {
    if (this->outgoingVelocity == comp.outgoingVelocity &&
        this->outgoingDirection.GetDistance(comp.outgoingDirection) < 0.001f &&
        this->outgoingBodyDirection.GetDistance(comp.outgoingBodyDirection) <  0.001f) {
      return true;
    } else {
      return false;
    }
  }

  bool operator < (const MissingAnim &comp) const {
    if (this->timesMissed < comp.timesMissed) return true; else return false;
  }

  Vector3 outgoingDirection;
  e_Velocity outgoingVelocity;
  Vector3 outgoingBodyDirection;
  mutable int timesMissed;
  mutable radian angleDifference;
};
*/

class Match {
public:
  Match(MatchData* matchData, const std::vector<IHIDevice*>& controllers);
  virtual ~Match();

  void Exit();

  void SetRandomSunParams();
  void RandomizeAdboards(boost::intrusive_ptr<Node> stadiumNode);
  void UpdateControllerSetup();
  void SpamMessage(const std::string& msg, int time_ms = 3000);
  int GetScore(int teamID) { return matchData->GetGoalCount(teamID); }
  Ball* GetBall() { return ball.get(); }
  Team* GetTeam(int teamID) { return teams[teamID].get(); }
  Player* GetPlayer(int playerID);
  void GetAllTeamPlayers(int teamID, std::vector<Player*>& players);
  void GetActiveTeamPlayers(int teamID, std::vector<Player*>& players);
  void GetOfficialPlayers(std::vector<PlayerBase*>& players);

  std::shared_ptr<AnimCollection> GetAnimCollection() { return anims; }

  const MentalImage* GetMentalImage(int history_ms);
  void UpdateLatestMentalImageBallPredictions();

  void ResetSituation(const Vector3& focusPos);

  void Pause(bool doPause) { pause = doPause; if(doPause)for(auto& team:teams)if(team)team->CancelMobileReception(); }
  bool GetPause() { return pause; }
  void SetMatchPhase(e_MatchPhase newMatchPhase);
  e_MatchPhase GetMatchPhase() const { return matchPhase; }
  unsigned long GetPeriodEnd_ms() const { return periodClock.End(); }
  int GetAddedMinutes() const { return periodClock.AddedMinutes(); }
  void SetMobileBreakCamera(bool enabled) { mobileBreakCamera.store(enabled); }
  void SetMobileBreakPresentation(int mode) { mobileBreakPresentation.store(mode); }

  void StartPlay() { inPlay = true; }
  void StopPlay() { inPlay = false; }
  bool IsInPlay() const { return inPlay; }

  void StartSetPiece() { inSetPiece = true; }
  void StopSetPiece() { inSetPiece = false; }
  bool IsInSetPiece() const { return inSetPiece; }
  Referee* GetReferee() { return referee.get(); }
  Officials* GetOfficials() { return officials.get(); }
  const RefereeBuffer& GetRefereeBuffer() { return referee->GetBuffer(); };

  void SetGoalScored(bool onOff) {
    if (onOff == false)
      ballIsInGoal = false;
    goalScored = onOff;
  }
  bool IsGoalScored() const { return goalScored; }
  const ufg::MobilePowerShot& GetMobilePowerShot() const { return mobilePowerShot; }
  void SetMobilePowerShot(const ufg::MobilePowerShot& value) { mobilePowerShot=value; }
  unsigned long GetGoalPresentationTime_ms() const { return goalScoredTimer; }
  Player* GetLastGoalScorer() const { return lastGoalScorer; }
  // UFG 2027 career: the footballer's own match line (all zero without a career player).
  struct CareerLine {
    bool present = false, played = false;
    int goals = 0, assists = 0, shots = 0, passes = 0, completed = 0, touches = 0, side = -1;
  };
  CareerLine GetCareerLine() const;
  int GetCareerCoachTeam() const { return careerCoachTeam; }
  // 2027: a shot the keeper is beaten by (one roll per shot): he still dives, but misses.
  void SetKeeperBeatenShot(unsigned long shotTouch_ms) { keeperBeatenShot = shotTouch_ms; }
  bool IsKeeperBeatenShot(unsigned long shotTouch_ms) const { return keeperBeatenShot == shotTouch_ms; }
  bool LastGoalWasOwnGoal() const { return mobileLastOwnGoal; }
  int GetLastScorerGoalCount() const {
    auto i=lastGoalScorer?mobileScorerGoals.find(lastGoalScorer->GetID()):mobileScorerGoals.end();
    return i==mobileScorerGoals.end()?0:i->second;
  }
  int GetGoalCelebrationStyle() const;
  unsigned long GetGoalPresentationWipe_ms() const {return ufg::GoalStyleWipe(GetGoalCelebrationStyle());}
  unsigned long GetGoalPresentationEnd_ms() const {return ufg::GoalStyleEnd(GetGoalCelebrationStyle());}
  bool CanSkipMobileGoalPresentation() const {return goalScored&&!pause&&goalScoredTimer>=600&&goalScoredTimer<GetGoalPresentationEnd_ms();}
  void SkipMobileGoalPresentation(){if(CanSkipMobileGoalPresentation())mobileGoalSkipRequested=true;}
  unsigned long GetGoalReplayTime_ms() const { return actualTime_ms >= goalScoredTimer ? actualTime_ms-goalScoredTimer : 10; }
  int GetLastGoalTeamID() const { return lastGoalTeamID; }
  void SetLastTouchTeamID(int id, e_TouchType touchType = e_TouchType_Intentional_Kicked) {
    lastTouchTeamIDs[touchType] = id;
    lastTouchTeamID = id;
    referee->BallTouched();
  }
  int GetLastTouchTeamID(e_TouchType touchType) const { return lastTouchTeamIDs[touchType]; }
  int GetLastTouchTeamID() const { return lastTouchTeamID; }
  Team* GetLastTouchTeam(e_TouchType touchType) {
    if (lastTouchTeamIDs[touchType] != -1)
      return teams[lastTouchTeamIDs[touchType]].get();
    else
      return 0;
  }
  Team* GetLastTouchTeam() {
    if (lastTouchTeamID != -1)
      return teams[lastTouchTeamID].get();
    else
      return teams[0].get();
  }
  Player* GetLastTouchPlayer(e_TouchType touchType) {
    if (GetLastTouchTeam(touchType))
      return GetLastTouchTeam(touchType)->GetLastTouchPlayer(touchType);
    else
      return 0;
  }
  Player* GetLastTouchPlayer() {
    if (GetLastTouchTeam())
      return GetLastTouchTeam()->GetLastTouchPlayer();
    else
      return 0;
  }
  float GetLastTouchBias(int decay_ms, unsigned long time_ms = 0) {
    if (GetLastTouchTeam())
      return GetLastTouchTeam()->GetLastTouchBias(decay_ms, time_ms);
    else
      return 0;
  }
  bool IsBallInGoal() const { return ballIsInGoal; }

  signed int GetBestPossessionTeamID();
  Player* GetDesignatedPossessionPlayer() { return designatedPossessionPlayer; }
  Player* GetBallRetainer() { return ballRetainer; }
  void SetBallRetainer(Player* retainer) { ballRetainer = retainer; }

  float GetAveragePossessionSide(int time_ms) const {
    return possessionSideHistory->GetAverage(time_ms);
  }

  unsigned long GetIterations() const { return iterations.GetData(); }
  unsigned long GetMatchTime_ms() const { return matchTime_ms; }
  unsigned long GetActualTime_ms() const { return actualTime_ms; }
  // 2027.56: the plan of this match's presentation (mobilematchintro.hpp). A skip only moves its
  // end: the same fade to black and back follows.
  ufg::IntroPlan GetIntroPlan() const;
  unsigned long MobilePresentationDuration_ms() const {
    // 2027.7: the trailer plays a longer, scripted presentation.
    if (trailer.active) return ufg::trailer::PresentationDuration;
    const unsigned long end = GetIntroPlan().end;
    return presentationCut_ms ? std::min(presentationCut_ms, end) : end;
  }
  // Time since the picture began to go to black at the end of the presentation, -1: not now.
  long GetIntroOut_ms() const;
  // 2027.55: the player in the close-up of the presentation now (null: none) and since when.
  Player* GetIntroHero(unsigned long& time_ms, int& side);
  Player* introHeroes[2] = {nullptr, nullptr};
  void ApplyTrainingFormation(bool spawnProps = false);
  int GetMatchImportance() const { return matchImportance; }
  bool IsMobilePreMatchPresentationActive() const {
    if (preMatchPresentationSkipped) return false;
#ifdef __ANDROID__
    if (ufg::training::IsTrainingActive()) return false;
#endif
    return actualTime_ms < MobilePresentationDuration_ms();
  }
  unsigned long GetMobilePresentationTime_ms() const {
    return preMatchPresentationSkipped ? MobilePresentationDuration_ms() :
      std::min(actualTime_ms, MobilePresentationDuration_ms());
  }
  // UFG_TRAILER_BEGIN: in-game cinematic trailer (Settings -> "Трейлер").
  bool IsTrailer() const { return trailer.active; }
  // Scripted commands for a player during the trailer attack; false = normal AI.
  bool TrailerCommand(Player* player, std::vector<PlayerCommand>& commandQueue);
  // The scripted shot always beats the keeper (he still dives).
  bool TrailerForcesGoal() const { return trailer.active && trailer.stage >= 2; }
  float TrailerBlack() const { return trailer.black; }
  int TrailerCard() const { return trailer.card; }  // mobiletrailer.hpp, CardAt
  float TrailerDive(const PlayerBase* player, float& side) const;  // 0..1 of the film's dive
  bool TrailerEyes(const PlayerBase* player, Vector3& target) const;  // whom a star looks at now
  std::string TrailerName() const;                  // of the star on the screen
  int TrailerMusic() const { return trailer.music; }  // 0 none, 1 opening, 2 the move, 3 the goal
  float TrailerCardAlpha() const { return trailer.cardAlpha; }
  float TrailerBlackRate() const { return trailer.blackRate; }  // per game ms
  float TrailerCardRate() const { return trailer.cardRate; }
  bool TrailerFinished() const { return trailer.finished; }
  void SkipTrailer() {
    trailer.finished = true;
    EnvironmentManager::GetInstance().SetGameTimeScale(1.f);
  }
  // UFG_TRAILER_END
  void SkipMobilePreMatchPresentation();

  void GameOver();
  // UFG_MOBILE_LINEUP_BEGIN
  bool SwapMobileLineup(int teamID,int firstID,int secondID);
  // UFG_MOBILE_LINEUP_END

  void AddExcitementBoost(float amount, int duration_ms);
  void ToggleStatsOverlay();

  void GetCameraParams(float& zoom, float& height, float& fov, float& angleFactor);
  void SetCameraParams(float zoom, float height, float fov, float angleFactor);

  void UpdateIngameCamera();

  boost::intrusive_ptr<Camera> GetCamera() { return camera; }
  void PutRoomHud() { radar->Put();if(playerHUD)playerHUD->Hide(); } // UFG_ROOM: local control label is supplied by peer HUD.
  boost::intrusive_ptr<Node> GetRoomCameraNode() { return cameraNode; } // UFG_ROOM
  std::shared_ptr<AnimCollection> GetAnims() { return anims; }

  void Get();
  void Process();
  void PreparePutBuffers();
  void FetchPutBuffers();
  void Put();

  boost::intrusive_ptr<Node> GetDynamicNode();

  void ApplyReplayFrame(unsigned long replayTime_ms);

  void FollowCamera(Quaternion& orientation, Quaternion& nodeOrientation, Vector3& position,
                    float& FOV, const Vector3& targetPosition, float zoom);
  void SetReplayCamera(int camType, const Vector3& target, float modifierValue);

  void SetAutoUpdateIngameCamera(bool autoUpdate = true) {
    if (autoUpdate != autoUpdateIngameCamera) {
      camPos.clear();
      autoUpdateIngameCamera = autoUpdate;
    }
  }

  int GetReplaySize_ms();
  int GetReplayCamCount();

  void ProcessReplayMessages();
  Lockable<ReplayState> replayState;

  MatchData* GetMatchData() { return matchData; }

  float GetMatchDurationFactor() const { return matchDurationFactor; }
  float GetMatchDifficulty() const { return matchDifficulty; }
  // 2027.55: the level a computer team plays at.
  float GetTeamDifficulty(int teamID) const;
  ufg::CpuProfile GetCpuProfile(int teamID) const {
    return ufg::CpuProfileFor(GetTeamDifficulty(teamID));
  }

  std::vector<Vector3>& GetAnimPositionCache(Animation* anim) {
    return animPositionCache.find(anim)->second;
  }

  void UploadGoalNetting();

  unsigned long GetPreviousProcessTime_ms() {
    return previousProcessTime_ms;
  }  // always around 10ms, not a very useful function, probably
  unsigned long GetPreviousPreparePutTime_ms() { return previousPreparePutTime_ms; }
  unsigned long GetPreviousPutTime_ms() { return previousPutTime_ms; }
  int GetTimeSincePreviousProcess_ms() { return timeSincePreviousProcess_ms; }
  int GetTimeSincePreviousPreparePut_ms() { return timeSincePreviousPreparePut_ms; }
  int GetTimeSincePreviousPut_ms() { return timeSincePreviousPut_ms; }

  // void AddMissingAnim(const MissingAnim &someAnim);

  // not sure about how signals work in this game at the moment. whole menu/game thing needs a
  // rethink, i guess
  boost::signals2::signal<void(Match*)> sig_OnMatchPhaseChange;
  boost::signals2::signal<void(Match*)> sig_OnShortReplayMoment;
  boost::signals2::signal<void(Match*)> sig_OnExtendedReplayMoment;
  boost::signals2::signal<void(Match*)> sig_OnGameOver;
  boost::signals2::signal<void(Match*)> sig_OnCreatedMatch;
  boost::signals2::signal<void(Match*)> sig_OnExitedMatch;

protected:
  ufg::MobilePowerShot mobilePowerShot;
  PeriodClock periodClock;
  std::atomic<bool> mobileBreakCamera{false};
  std::atomic<int> mobileBreakPresentation{0};
  bool mobileBreakRenderActive=false; // render thread only
  void GetReplaySpatials(std::list<boost::intrusive_ptr<Spatial>>& spatials);
  void CaptureReplayFrame(unsigned long replayTime_ms);
  bool CheckForGoal(signed int side);

  void CalculateBestPossessionTeamID();
  void UpdateCrowdAudio();
  void CheckHumanoidCollisions();
  void CheckHumanoidCollision(Player* p1, Player* p2, std::vector<PlayerBounce>& p1Bounce,
                              std::vector<PlayerBounce>& p2Bounce);
  void CheckBallCollisions();

  void PrepareGoalNetting();
  void UpdateGoalNetting(bool ballTouchesNet = false);

  // for stuff like animation smoothing, we could need the time elapsed since last Put() and such
  unsigned long previousProcessTime_ms;
  unsigned long previousPreparePutTime_ms;
  unsigned long previousPutTime_ms;
  int timeSincePreviousProcess_ms{};
  int timeSincePreviousPreparePut_ms{};
  int timeSincePreviousPut_ms{};

  MatchData* matchData;
  std::unique_ptr<Team> teams[2];

  std::unique_ptr<Officials> officials;

  boost::intrusive_ptr<Node> dynamicNode;

  boost::intrusive_ptr<Node> cameraNode;
  boost::intrusive_ptr<Camera> camera;
  boost::intrusive_ptr<AudioReceiver> audioReceiver;
  boost::intrusive_ptr<Node> sunNode;

  boost::intrusive_ptr<Node> stadiumNode;
  boost::intrusive_ptr<Node> goalsNode;
  boost::intrusive_ptr<Node> crowdDetailNode;
  std::vector<boost::intrusive_ptr<Node>> crowdDetailFans;
  std::vector<Vector3> crowdDetailBasePositions;
  std::vector<boost::intrusive_ptr<Node>> crowdIntroFans;  // presentation-only supporters
  int matchImportance = 0;  // ufg::MatchImportance (mobiletifo.hpp)
  // UFG_TRAILER_STATE_BEGIN
  struct TrailerState {
    bool active = false, finished = false;
    int stage = 0;  // 0 opening, 1 kick-off behind the black, 2 attack, 3 goal, 4 end card
    int leg = 0;    // of the attack (ufg::trailer::Legs); LegCount: the shot is in the air
    int phase = 0;  // of a leg: 0 with the ball, 1 the kick, 2 the ball on its way
    unsigned long attackStart = 0, phaseStart = 0, kickAt = 0, arriveAt = 0, shotTouch = 0, diveAt = 0;
    unsigned long goalAt = 0, endStart = 0, lastTick = 0, cutDone = 0;
    Player* star[ufg::trailer::StarCount] = {};
    Player* keeper = nullptr;
    std::vector<Player*> column[2];  // the walk-out, the first man first
    float attack = 1.f;              // +1: the home side attacks towards +x
    Vector3 corner;
    std::map<int, Vector3> base;  // where the others belong
    float black = 1.f, cardAlpha = 0.f, blackRate = 0.f, cardRate = 0.f;
    int card = 0, music = 0;
    ufg::GoalScene scene;  // the celebrations of the film
    unsigned long sceneStart = 0, sceneFrom = 0, sceneTime = 0;
    bool camValid = false;
    Vector3 camEye, camFocus, camWay;
    float camFov = 40.f;
    int lastShot = -1;
    std::set<int> hidden;  // left out of the shot: in front of the lens
  };
  TrailerState trailer;
  bool trailerWalkRendered = false;
  void CastTrailer();
  void ProcessTrailer();
  void StartTrailerAttack();
  void PlayTrailerAttack();
  void BuildTrailerScene(int hero, int style);
  void SendTrailerBall(const Vector3& target, float seconds);
  void AimTrailerShot(float speed);
  void KeepTrailerBall(Player* p, float reach = 1.15f);
  Vector3 TrailerPlace(Player* p, const Vector3& base, bool opponent);
  bool TrailerCamera();  // true: the trailer owns the camera this tick
  void PutTrailerWalkout(unsigned long putTime_ms);
  // UFG_TRAILER_STATE_END
  int crowdDetailBaseColumns = 0;

  // camera user settings
  float cameraUserZoom{};
  float cameraUserHeight{};
  float cameraUserFOV{};
  float cameraUserAngleFactor{};

  std::shared_ptr<AnimCollection> anims;

  const std::vector<IHIDevice*>& controllers;

  std::unique_ptr<Ball> ball;

  std::vector<std::shared_ptr<MentalImage>>
      mentalImages;  // [index] == index * 10 ms ago ([0] == now)

  std::unique_ptr<Gui2ScoreBoard> scoreboard;
  std::unique_ptr<Gui2PlayerHUD> playerHUD;
  std::unique_ptr<Gui2Radar> radar;
  std::unique_ptr<Gui2TacticsDebug> tacticsDebug;
  std::unique_ptr<Gui2Caption> messageCaption;
  std::unique_ptr<Gui2StatsOverlay> statsOverlay;
  unsigned long messageCaptionRemoveTime_ms;
  // 2027.31: SpamMessage is called by the simulation (referee, goals) but drawing the caption
  // renders text from the font asset, which the render thread reads at the same time (crash in
  // inflate/AAsset_seek on a Xiaomi). The text is queued here and drawn in Put.
  std::mutex pendingMessageMutex;
  std::string pendingMessage;
  int pendingMessageTime_ms = -1;
  unsigned long pendingMessageStamp_ms = 0;

  mutable Lockable<unsigned long> iterations;
  TaskSequenceInfo gameSequenceInfo;
  unsigned long matchTime_ms;
  double matchTimeExact_ms{};
  unsigned long actualTime_ms;
  unsigned long buf_matchTime_ms;
  unsigned long buf_actualTime_ms;
  unsigned long fetchedbuf_matchTime_ms;
  unsigned long fetchedbuf_actualTime_ms;
  unsigned long goalScoredTimer;
  ufg::GoalScene mobileGoalScene,buf_mobileGoalScene,fetchedbuf_mobileGoalScene;
  unsigned long buf_mobileGoalTime=0,fetchedbuf_mobileGoalTime=0;
  std::map<int,int> mobileScorerGoals;
  std::map<int,int> mobileAssists;
  unsigned long keeperBeatenShot = ~0ul;
  // UFG 2027 career: locked footballer, close chase camera and the coach's touchline calls.
  Player* careerFocus = nullptr;
  int careerFocusTeam = -1, careerCoachTeam = -1;
  bool careerChase = false, chaseInit = false;
  ufg::CareerCameraState careerCamera;  // 2027.39: careercamera.hpp
  unsigned long chasePrevious_ms = 0;
  void CareerChaseCamera();
  void ApplyCoachInstruction(int instruction);
  bool mobileLastOwnGoal=false,mobileGoalSkipRequested=false;

  bool pause{};
  bool preMatchPresentationSkipped{};
  unsigned long presentationCut_ms = 0;  // 2027.56: its end after a skip
  e_MatchPhase matchPhase{e_MatchPhase_PreMatch};  // 0 - first half; 1 - second half; 2 - 1st extra time; 3 - 2nd extra
                            // time; 4 - penalties
  bool inPlay{};
  bool inSetPiece{};
  bool goalScored{};  // true after goal scored, false again after next match state change
  bool ballIsInGoal = false;  // 2027.45: read by Ball::Ball() before Match::Match() set it (UBSan)
  int lastGoalTeamID{};
  Player* lastGoalScorer;
  int lastTouchTeamIDs[e_TouchType_SIZE];
  int lastTouchTeamID{};
  signed int bestPossessionTeamID;
  Player* designatedPossessionPlayer;
  Player* ballRetainer;

  bool gameOver{};

  boost::intrusive_ptr<Node> fullbodyNode;
  std::map<Vector3, Vector3> colorCoords;

  std::unique_ptr<ValueHistory<float>> possessionSideHistory;

  bool autoUpdateIngameCamera{};

  // UFG_DYNAMIC_WIDE_BEGIN: camera-only state; no simulation/animation state.
#if defined(__ANDROID__) || defined(UFG_DESKTOP_MOBILE_CAMERA)
  ufg::DynamicWideCamera mobileBroadcastCamera;
  // 2026.21.5 referee close-up while a card is shown (0 = broadcast, 1 = close-up).
  float refereeShot = 0.f;
  bool refereeCardShot = false;
  unsigned long offsideFlagUp_ms = 0;     // since when his raised-flag clip runs
  unsigned long offsideShotStart_ms = 0;  // 2027.53: cut to the assistant with his flag up
  unsigned long refereeShotStart_ms = 0;  // 2027.39 cinematic card shot
  Vector3 refereeShotSide = Vector3(0, -1, 0);
  bool refereeShotArrived = false;  // 2027.53: the second shot, on the card itself
  unsigned long refereeShotPrevious_ms = 0;
  Vector3 refereeShotFocus;
#endif
  // UFG_DYNAMIC_WIDE_END
  // camera
  Quaternion cameraOrientation;
  Quaternion cameraNodeOrientation;
  Vector3 cameraNodePosition;
  float cameraFOV{};
  float cameraNearCap{};
  float cameraFarCap{};

  TemporalSmoother<Quaternion> buf_cameraOrientation;
  TemporalSmoother<Quaternion> buf_cameraNodeOrientation;
  TemporalSmoother<Vector3> buf_cameraNodePosition;
  TemporalSmoother<float> buf_cameraFOV;
  float buf_cameraNearCap{};
  float buf_cameraFarCap{};
  Quaternion fetchedbuf_cameraOrientation;
  Quaternion fetchedbuf_cameraNodeOrientation;
  Vector3 fetchedbuf_cameraNodePosition;
  float fetchedbuf_cameraFOV{};
  float fetchedbuf_cameraNearCap{};
  float fetchedbuf_cameraFarCap{};

  int fetchedbuf_timeDelta{};

  unsigned int lastBodyBallCollisionTime_ms;

  std::deque<Vector3> camPos;  // todo: circular buffer?

  std::unique_ptr<Referee> referee;

  std::shared_ptr<MenuTask> menuTask;

  std::shared_ptr<Scene3D> scene3D;

  boost::intrusive_ptr<Sound> crowd01;
  boost::intrusive_ptr<Sound> crowd02;

  std::vector<std::unique_ptr<ReplaySpatial>> replay;
  blunted::circular_buffer<ReplayBallTouchesNetFrame> replayBallTouchesNetFrames;
  bool resetNetting{};
  bool nettingHasChanged{};

  float excitement{};
  float excitementEventBoost{};
  int excitementEventTimer_ms{};
  float crowdAmbientGain{};
  float crowdReactionGain{};

  Vector3 previousBallPos;

  float matchDurationMinutes;
  float matchDurationFactor;
  float matchTimeScale;

  std::map<Animation*, std::vector<Vector3>> animPositionCache;

  std::vector<Vector3> nettingMeshesSrc[2];
  std::vector<float*> nettingMeshes[2];

  // boost::intrusive_ptr<Light> lightTest[100];

  // todo: this is temporary
  bool _positionLogging;
  std::ofstream positionLogFile;

  // std::vector<MissingAnim> missingAnims;

  float matchDifficulty;
};

#endif
