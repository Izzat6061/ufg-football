// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "gametask.hpp"
#include "systems/graphics/mobile_render_policy.hpp"
#include "systems/audio/rendering/mobile_audio_scene.hpp"
#ifdef __ANDROID__
#include "mobile_room.hpp"
extern "C" void UFG_ApplyMobileInput();
extern "C" void UFG_PublishPlayerMarker();
#endif

#include "blunted.hpp"
#include "framework/scheduler.hpp"
#include "main.hpp"
#include "managers/resourcemanagerpool.hpp"
#include "managers/taskmanager.hpp"

void UploadFullbodyModel::Update() {
  for (unsigned int i = 0; i < geometryToUpload.size(); i++) {
    geometryToUpload.at(i)->OnUpdateGeometryData(false);
  }
}

GameTask::GameTask() {
  match = 0;
  menuScene = 0;

  // prohibits deletion of the scene before this object is dead
  scene3D = GetScene3D();
}

GameTask::~GameTask() {
  if (Verbose())
    printf("exiting gametask.. ");
  Exit();
  if (Verbose())
    printf("done\n");
}

void GameTask::Exit() {
  Action(e_GameTaskMessage_StopMatch);
  Action(e_GameTaskMessage_StopMenuScene);

  ResourceManagerPool::GetInstance().CleanUp();

  scene3D.reset();
}

void GameTask::Action(e_GameTaskMessage message) {
  switch (message) {
    case e_GameTaskMessage_StartMatch: {
      ufg::matchLoopsAudible.store(true);
      if (Verbose())
        printf("*gametaskmessage: starting match\n");

      GetGraphicsSystem()->getPhaseMutex.lock();
      MatchData* matchData = GetMenuTask()->GetMatchData();
      assert(matchData);
      Match* tmpMatch = new Match(matchData, GetControllers());

      matchLifetimeMutex.lock();
      matchPutBufferMutex.lock();
      assert(!match);
      match = tmpMatch;
#ifdef __ANDROID__
      ufg::room::MarkLoaded();
#endif
      GetScheduler()->ResetTaskSequenceTime("game");
      matchPutBufferMutex.unlock();
      matchLifetimeMutex.unlock();
      GetGraphicsSystem()->getPhaseMutex.unlock();
    } break;

    case e_GameTaskMessage_StopMatch:
      // Stop crowd immediately, before waiting for graphics locks or cleanup.
      ufg::matchLoopsAudible.store(false);
      if (Verbose())
        printf("*gametaskmessage: stopping match\n");

      GetGraphicsSystem()->getPhaseMutex.lock();
      matchLifetimeMutex.lock();
      matchPutBufferMutex.lock();
      // assert(match);
      if (match) {
        match->Exit();
        delete match;
        match = 0;
      }
      matchPutBufferMutex.unlock();
      matchLifetimeMutex.unlock();
      GetGraphicsSystem()->getPhaseMutex.unlock();
      break;

    case e_GameTaskMessage_StartMenuScene:
      if (Verbose())
        printf("*gametaskmessage: starting menu scene\n");

      GetGraphicsSystem()->getPhaseMutex.lock();
      menuSceneLifetimeMutex.lock();
      assert(!menuScene);
      menuScene = new MenuScene();
      GetScheduler()->ResetTaskSequenceTime("game");
      menuSceneLifetimeMutex.unlock();
      GetGraphicsSystem()->getPhaseMutex.unlock();
      break;

    case e_GameTaskMessage_StopMenuScene:
      if (Verbose())
        printf("*gametaskmessage: stopping menu scene\n");

      GetGraphicsSystem()->getPhaseMutex.lock();
      menuSceneLifetimeMutex.lock();
      // assert(menuScene);
      if (menuScene) {
        delete menuScene;
        menuScene = 0;
      }
      menuSceneLifetimeMutex.unlock();
      GetGraphicsSystem()->getPhaseMutex.unlock();
      break;

    default:
      break;
  }
}

void GameTask::GetPhase() {
  // process messageQueue
  if (match)
    match->Get();
  if (menuScene)
    menuScene->Get();
}

void GameTask::ProcessPhase() {
#ifdef __ANDROID__
  UFG_ApplyMobileInput();
#endif
  for (unsigned int i = 0; i < GetControllers().size(); i++) {
    GetControllers().at(i)->Process();
  }

  if (match) {
    match->Process();

    matchPutBufferMutex.lock();
    match->PreparePutBuffers();
    matchPutBufferMutex.unlock();
  }

  if (menuScene) {
    menuScene->Process();
  }
}

void GameTask::PutPhase() {
  std::vector<boost::intrusive_ptr<UpdateFullbodyModel>> updateFullbodyModels;
  std::vector<boost::intrusive_ptr<UploadFullbodyModel>> uploadFullbodyModels;
  std::vector<PlayerBase*> playersToProcess;

  matchLifetimeMutex.lock();

  if (match) {
    matchPutBufferMutex.lock();
    match->FetchPutBuffers();
    matchPutBufferMutex.unlock();

#ifdef __ANDROID__
    if(!ufg::room::Guest()||!ufg::room::Active())match->Put();
    ufg::room::Render(match);
#else
    match->Put();
#endif
#ifdef __ANDROID__
    UFG_PublishPlayerMarker();
#endif

    std::vector<Player*> players;
    match->GetActiveTeamPlayers(0, players);
    match->GetActiveTeamPlayers(1, players);
    std::vector<PlayerBase*> officials;
    match->GetOfficialPlayers(officials);

    for (unsigned int i = 0; i < players.size(); i++) {
      bool smoothVisible=false;
#ifdef __ANDROID__
      const auto position=players.at(i)->GetGeomPosition();
      const auto foot=GetProjectedCoord(position,match->GetCamera());
      const auto head=GetProjectedCoord(position+Vector3(0,0,2.3f),match->GetCamera());
      smoothVisible=ufg::PlayerVisibleForSmoothSkin(foot.coords[0],foot.coords[1],head.coords[1]);
#endif
      if (match->GetPause() || smoothVisible || players.at(i)->NeedsModelUpdate()) {
#ifdef __ANDROID__
        // Thirteen matrices, no CPU vertex deformation or mesh upload. Skip two
        // worker-job waves and redundant geometry messages for initialized GPU
        // palettes. CPU officials/fallback retain the existing worker pipeline.
        if(players.at(i)->UsesMobileGpuSkin()){players.at(i)->UpdateFullbodyModel();continue;}
#endif
        playersToProcess.push_back(players.at(i));
      }
    }
    for (unsigned int i = 0; i < officials.size(); i++) {
#ifdef __ANDROID__
      // Three CPU officials fit one direct update; no worker allocation/wait waves.
      officials.at(i)->UpdateFullbodyModel();
      auto geometry=boost::static_pointer_cast<Geometry>(officials.at(i)->GetFullbodyNode()->GetObject("fullbody"));
      geometry->OnUpdateGeometryData(false);
#else
      playersToProcess.push_back(officials.at(i));
#endif
    }

    // printf("%i players, %i threads.\n", playersToProcess.size(), threadCount);
    unsigned int playersPerThread = 7;
    unsigned int playerStartIndex = 0;
    while (playerStartIndex < playersToProcess.size()) {
      std::vector<PlayerBase*> playersToProcessInThread;
      for (unsigned int p = 0; p < playersPerThread; p++) {
        if (playerStartIndex + p >= playersToProcess.size())
          break;
        playersToProcessInThread.push_back(playersToProcess.at(playerStartIndex + p));
        // printf("adding player %i\n", playerStartIndex + p);
        //  unthreaded version: playersToProcess.at(playerStartIndex + p)->UpdateFullbodyModel();
      }
      playerStartIndex += playersPerThread;

      boost::intrusive_ptr<UpdateFullbodyModel> updateFullbodyModel(
          new UpdateFullbodyModel(playersToProcessInThread));
      updateFullbodyModels.push_back(updateFullbodyModel);
      TaskManager::GetInstance().EnqueueWork(updateFullbodyModel, true);
    }

    match->UploadGoalNetting();  // won't this block the whole process thing too? (opengl busy ==
                                 // wait, while mutex locked == no process)
  }

  for (unsigned int t = 0; t < updateFullbodyModels.size(); t++) {
    updateFullbodyModels.at(t)->Wait();
  }

  if (match) {
    unsigned int playersPerThread = 7;
    unsigned int playerStartIndex = 0;
    while (playerStartIndex < playersToProcess.size()) {
      std::vector<boost::intrusive_ptr<Geometry>> geometryToUploadInThread;
      for (unsigned int p = 0; p < playersPerThread; p++) {
        if (playerStartIndex + p >= playersToProcess.size())
          break;
        geometryToUploadInThread.push_back(boost::static_pointer_cast<Geometry>(
            playersToProcess.at(playerStartIndex + p)->GetFullbodyNode()->GetObject("fullbody")));
      }
      playerStartIndex += playersPerThread;

      boost::intrusive_ptr<UploadFullbodyModel> uploadFullbodyModel(
          new UploadFullbodyModel(geometryToUploadInThread));
      uploadFullbodyModels.push_back(uploadFullbodyModel);
      TaskManager::GetInstance().EnqueueWork(uploadFullbodyModel, true);

      // working on: maybe we need to use the gfx system get pointer somewhere here? too tired to
      // analyse this now :p
    }

  }  // !match

  matchLifetimeMutex.unlock();

  menuSceneLifetimeMutex.lock();
  if (menuScene)
    menuScene->Put();
  menuSceneLifetimeMutex.unlock();
}
