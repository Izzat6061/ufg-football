// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "referee.hpp"
#include "player/humanoid/humanoid_utils.hpp"

#include "../main.hpp"
#include "AIsupport/AIfunctions.hpp"
#include "managers/resourcemanagerpool.hpp"
#include "match.hpp"
#include "gameplaytuning.hpp"
#include "officials.hpp"
#include "crashnote.hpp"
#include "mobileoffside.hpp"
#include "mobiletraining.hpp"
#include "player/playerofficial.hpp"
#include "scene/objectfactory.hpp"
#include "utils/localization.hpp"

#include <cstdio>
#include <cstdlib>

Referee::Referee(Match* match) : match(match) {
   buffer.desiredSetPiece = e_SetPiece_KickOff;
   buffer.teamID = 0;
   buffer.stopTime = 0;
#ifdef __ANDROID__
   // The presentation comes first. Its picture goes to black, the teams take their places
   // (2027.56), it opens again and the normal kick-off whistle follows exactly once.
   buffer.prepareTime = ufg::training::IsTrainingActive() ? 100 :
       match->IsTrailer() ? ufg::trailer::PreparePlaces :
       match->GetIntroPlan().fade + ufg::kIntroPlaces_ms;
#else
   buffer.prepareTime = 0;
#endif
   buffer.startTime = buffer.prepareTime + 2000;
#ifdef __ANDROID__
   if (match->IsTrailer())
     buffer.startTime = ufg::trailer::PresentationDuration;
   else if (!ufg::training::IsTrainingActive())
     buffer.startTime = match->GetIntroPlan().fade + ufg::kIntroWhistle_ms;
#endif
   buffer.restartPos = Vector3(0, 0, 0);
   buffer.taker = nullptr;
   buffer.endPhase = true;
   buffer.active = true;

   foul.foulPlayer = nullptr;
   foul.foulVictim = nullptr;
   foul.foulType = 0;
   foul.advantage = false;
   foul.foulTime = 0;
   foul.hasBeenProcessed = true;

  afterSetPieceRelaxTime_ms = 0;

  // whistle

  // 2027.52: four whistles instead of one for everything: a short "pip" to start kick-offs,
  // free kicks and penalties, a firm blast for fouls and offside, two blasts at half time and
  // three (the last long) at full time (tools/audio/make_whistles.py).
  static const char* const kWhistleFiles[4] = {
      "media/sounds/whistle_go.wav", "media/sounds/whistle2.wav", "media/sounds/whistle_half.wav",
      "media/sounds/whistle_full.wav"};
  for (int i = 0; i < 4; i++) {
    boost::intrusive_ptr<Resource<SoundBuffer>> soundBufferRes =
        ResourceManagerPool::GetInstance()
            .GetManager<SoundBuffer>(e_ResourceType_SoundBuffer)
            ->Fetch(kWhistleFiles[i], true, true);
    whistle[i] = boost::static_pointer_cast<Sound>(ObjectFactory::GetInstance().CreateObject(
        "whistle" + std::to_string(i), e_ObjectType_Sound));
    GetScene3D()->CreateSystemObjects(whistle[i]);
    whistle[i]->SetSoundBuffer(soundBufferRes);
    whistle[i]->SetLoop(false);
    GetScene3D()->AddObject(whistle[i]);
  }

  // for usage in destructor
  scene3D = GetScene3D();
}

void Referee::Blow(int which, const Vector3& at) {
  if (which < 0 || which > 3 || !whistle[which])
    return;
  whistle[which]->SetPosition(at);
  whistle[which]->SetGain(0.3 * GetConfiguration()->GetReal("audio_volume", 0.5));
  whistle[which]->Poke(e_SystemType_Audio);
}

Referee::~Referee() {
  if (Verbose())
    printf("exiting referee.. ");

  for (auto& w : whistle) {
    scene3D->DeleteObject(w);
    w.reset();
  }

  if (Verbose())
    printf("done\n");
}

void Referee::Process() {
  // printf("%i", match->GetMatchState());
#ifdef __ANDROID__
  // 2027.47: training drills run without referee decisions (offside, fouls, restarts, half
  // time); the drill director below restarts the exercise itself.
  if (ProcessTrainingDrill())
    return;
#endif

  if (match->IsInPlay() && !match->IsInSetPiece()) {
    // 2027.53 preview check with a real foul (whistle, walk, card, restart): UFG_CARD_TEST=
    // yellow | red | second | advantage - once, on the man nearest to the ball carrier.
    static const char* cardTest = std::getenv("UFG_CARD_TEST");
    static const unsigned long cardTestAt =
        std::getenv("UFG_CARD_TEST_AT") ? std::strtoul(std::getenv("UFG_CARD_TEST_AT"), nullptr, 10) : 20000ul;
    static bool cardTestDone = false;
    // UFG_CARD_TEST=stress (2027.57): the man under control is sent off again and again, during play
    // and without the ceremony - what the crash report of 2027.56 came from.
    if (cardTest && std::string(cardTest) == "stress") {
      static unsigned long next = 9000;
      static int sent[2] = {0, 0};
      if (match->GetMatchTime_ms() > next) {
        next = match->GetMatchTime_ms() + 9000;
        const int team = sent[0] <= sent[1] ? 0 : 1;
        Player* man = match->GetTeam(team)->GetDesignatedTeamPossessionPlayer();
        if (sent[team] == 2)  // once the keeper
          for (const auto& p : match->GetTeam(team)->GetAllPlayers())
            if (p->IsActive() && p->GetFormationEntry().role == e_PlayerRole_GK)
              man = p.get();
        if (sent[team] < 4 && man && man->IsActive()) {
          sent[team]++;
          std::printf("[card] stress: player %d of team %d sent off at %lu\n", man->GetID(), team,
                      match->GetMatchTime_ms());
          std::fflush(stdout);
          man->GiveRedCard(match->GetActualTime_ms());
        }
      }
      cardTestDone = true;
    }
    if (cardTest && !cardTestDone && foul.hasBeenProcessed && match->GetMatchTime_ms() > cardTestAt) {
      Player* victim = match->GetDesignatedPossessionPlayer();
      Player* offender = nullptr;
      float nearest = 1000.f;
      std::vector<Player*> opponents;
      if (victim)
        match->GetActiveTeamPlayers(1 - victim->GetTeamID(), opponents);
      for (Player* p : opponents) {
        const float d = (p->GetPosition() - victim->GetPosition()).GetLength();
        // An advantage is only given outside the box.
        bool usable = std::string(cardTest) != "advantage" ||
                      std::fabs(victim->GetPosition().coords[0]) < pitchHalfW - 20.f;
        // 2027.60: wall | indirect | penalty - as soon as he is where such a kick is given.
        const float goalOff = (Vector3(-victim->GetTeam()->GetSide() * pitchHalfW, 0, 0) - victim->GetPosition()).GetLength();
        if (std::string(cardTest) == "wall" || std::string(cardTest) == "indirect")
          usable = goalOff > 19.f && goalOff < 30.f;
        if (std::string(cardTest) == "penalty")
          usable = goalOff < 14.f;
        if (usable && d < nearest && p->GetFormationEntry().role != e_PlayerRole_GK) {
          nearest = d;
          offender = p;
        }
      }
      if (offender) {
        cardTestDone = true;
        const std::string kind = cardTest;
        if (kind == "second")
          offender->GiveYellowCard(match->GetActualTime_ms());
        foul.foulType = kind == "red" ? 3 : kind == "wall" || kind == "penalty" ? 1 : 2;
        foul.advantage = kind == "advantage";
        foul.foulPlayer = offender;
        foul.foulVictim = victim;
        foul.foulTime = match->GetActualTime_ms();
        foul.foulPosition = victim->GetPosition();
        foul.hasBeenProcessed = false;
        if (kind == "indirect") {
          foul.hasBeenProcessed = true;
          foul.foulType = 0;
          Stop(e_SetPiece_FreeKick, victim->GetTeamID(), foul.foulPosition);
          buffer.indirect = true;
        }
        std::printf("[card] test foul: %s\n", cardTest);
        std::fflush(stdout);
      }
    }
    Vector3 ballPos = match->GetBall()->Predict(0);

    // some phase is over :[

#ifdef __ANDROID__
    if (match->GetMatchTime_ms() >= match->GetPeriodEnd_ms() &&
#else
    if (((match->GetMatchPhase() == e_MatchPhase_1stHalf && match->GetMatchTime_ms() > 2700000) ||
         (match->GetMatchPhase() == e_MatchPhase_2ndHalf && match->GetMatchTime_ms() > 5400000) ||
         (match->GetMatchPhase() == e_MatchPhase_1stExtraTime &&
          match->GetMatchTime_ms() > 6300000) ||
         (match->GetMatchPhase() == e_MatchPhase_2ndExtraTime &&
          match->GetMatchTime_ms() > 7200000)) &&
#endif
#ifdef __ANDROID__
        (fabs(ballPos.coords[0])<pitchHalfW-18 || match->GetMatchTime_ms()>=match->GetPeriodEnd_ms()+45000)) {
#else
        ballPos.coords[0] < 10 && ballPos.coords[0] > -10) {
#endif
      foul.advantage = false;
      // 2027.31: the period is over. A foul still under advantage is not turned into a free kick
      // (with a "foul (yellow card)" banner over the half-time/full-time whistle): a caution
      // it carries is recorded silently, as after a goal.
      PreservePendingCaution();
      foul.foulType = 0;
      foul.hasBeenProcessed = true;
      periodWhistle = true;
      if (!CheckFoul()) {
        match->StopPlay();
        Vector3 refPos(0, 0, 1.7f);
        if (match->GetOfficials() && match->GetOfficials()->GetReferee()) {
          refPos = match->GetOfficials()->GetReferee()->GetPosition() + Vector3(0, 0, 1.7f);
        }
        // Two blasts for half time, three for the end of the match (or of extra time).
        const bool halfTime = match->GetMatchPhase() == e_MatchPhase_1stHalf ||
                              match->GetMatchPhase() == e_MatchPhase_1stExtraTime;
        Blow(halfTime ? 2 : 3, refPos);

        buffer.desiredSetPiece = e_SetPiece_KickOff;
        buffer.stopTime = match->GetActualTime_ms();
        buffer.prepareTime = match->GetActualTime_ms() + 3000;
        buffer.startTime = buffer.prepareTime + 2000;
        buffer.restartPos = Vector3(0);
        buffer.active = true;
        buffer.endPhase = true;
        if (match->GetMatchPhase() == e_MatchPhase_1stHalf ||
            match->GetMatchPhase() == e_MatchPhase_1stExtraTime) {
          buffer.teamID = 1;
        } else {
          buffer.teamID = 0;
        }

        e_MatchPhase nextPhase;
        if (match->GetMatchPhase() == e_MatchPhase_1stHalf)
          nextPhase = e_MatchPhase_2ndHalf;
        if (match->GetMatchPhase() == e_MatchPhase_2ndHalf)
          nextPhase = e_MatchPhase_1stExtraTime;
        if (match->GetMatchPhase() == e_MatchPhase_1stExtraTime)
          nextPhase = e_MatchPhase_2ndExtraTime;
        if (match->GetMatchPhase() == e_MatchPhase_2ndExtraTime)
          nextPhase = e_MatchPhase_Penalties;
        match->SetMatchPhase(nextPhase);
      }
    }

    // goal kick / corner

    if (match->IsInPlay() && fabs(ballPos.coords[0]) > pitchHalfW + lineHalfW + 0.11) {
      foul.advantage = false;
      bool isFoul = false;
      if (!match->IsGoalScored())
        isFoul = CheckFoul();
      else {
        PreservePendingCaution();
        foul.foulType = 0;
        foul.hasBeenProcessed = true;
      }
      if (isFoul == false) {
        match->StopPlay();

        // corner, goal kick or kick off?
        signed int lastSide = -1;
         Team* lastTouchTeam = match->GetLastTouchTeam();
         if (lastTouchTeam == nullptr)
           lastTouchTeam = match->GetTeam(0);
        lastSide = lastTouchTeam->GetSide();

        if (match->IsGoalScored()) {
          buffer.desiredSetPiece = e_SetPiece_KickOff;
          buffer.stopTime = match->GetActualTime_ms();
#ifdef __ANDROID__
          // Preserve the full goal broadcast until its replay handoff.
          buffer.prepareTime = match->GetActualTime_ms() +
                               match->GetGoalPresentationEnd_ms();
#else
          buffer.prepareTime = match->GetActualTime_ms() + 6000;
#endif
          buffer.startTime = buffer.prepareTime + 2000;
          buffer.restartPos = Vector3(0, 0, 0);
          buffer.teamID = abs(match->GetLastGoalTeamID() - 1);

        } else if ((ballPos.coords[0] > 0 && lastSide > 0) ||
                   (ballPos.coords[0] < 0 && lastSide < 0)) {
          buffer.desiredSetPiece = e_SetPiece_Corner;
          buffer.stopTime = match->GetActualTime_ms();
          buffer.prepareTime = match->GetActualTime_ms() + 2000;
          buffer.startTime = buffer.prepareTime + 2000;
          float y = ballPos.coords[1];
          if (y > 0)
            y = pitchHalfH;
          else
            y = -pitchHalfH;
          buffer.restartPos = Vector3(pitchHalfW * lastSide, y, 0);
          buffer.teamID = abs(lastTouchTeam->GetID() - 1);
          match->GetMatchData()->RecordCorner(buffer.teamID);  // 2027.33

        } else {
          buffer.desiredSetPiece = e_SetPiece_GoalKick;
          buffer.stopTime = match->GetActualTime_ms();
          buffer.prepareTime = match->GetActualTime_ms() + 2000;
          buffer.startTime = buffer.prepareTime + 2000;
          buffer.restartPos = Vector3(pitchHalfW * 0.92 * -lastSide, 0, 0);
          buffer.teamID = abs(lastTouchTeam->GetID() - 1);
        }

        buffer.active = true;
      }
    }

    // over sideline

    if (match->IsInPlay() && afterSetPieceRelaxTime_ms == 0) {
      if (fabs(ballPos.coords[1]) > pitchHalfH + lineHalfW + 0.11) {
        foul.advantage = false;
         if (!CheckFoul()) {
           match->StopPlay();
           Team* lastTouchTeam = match->GetLastTouchTeam();
           if (lastTouchTeam == nullptr)
             lastTouchTeam = match->GetTeam(0);
          buffer.teamID = abs(lastTouchTeam->GetID() - 1);
          buffer.desiredSetPiece = e_SetPiece_ThrowIn;
          buffer.stopTime = match->GetActualTime_ms();
          buffer.prepareTime = match->GetActualTime_ms() + 2000;
          buffer.startTime = buffer.prepareTime + 2000;
          buffer.restartPos.coords[0] =
              clamp(ballPos.coords[0], -pitchHalfW + 0.6f, pitchHalfW - 0.6f);
          if (ballPos.coords[1] > 0)
            buffer.restartPos.coords[1] = pitchHalfH;
          if (ballPos.coords[1] <= 0)
            buffer.restartPos.coords[1] = -pitchHalfH;
          buffer.restartPos.coords[2] = 0;
          buffer.active = true;
        }
      }
    }

    CheckFoul();
    WatchKeeper();

  } else {  // not in play, maybe something needs to happen?

    ProcessCards();  // 2027.53: before the restart below - it waits for the card

    if (!match->IsInPlay() && !match->IsInSetPiece() && buffer.active == true) {
      // 2027.52: the stop whistle is for fouls and offside (free kick / penalty) only - a ball
      // that simply went out for a throw-in, corner or goal kick is not whistled.
      if (buffer.stopTime + 300 == match->GetActualTime_ms() && buffer.endPhase == false &&
          (buffer.desiredSetPiece == e_SetPiece_FreeKick || buffer.whistled ||
           buffer.desiredSetPiece == e_SetPiece_Penalty)) {
        Vector3 refPos(0, 0, 1.7f);
        if (match->GetOfficials() && match->GetOfficials()->GetReferee()) {
          refPos = match->GetOfficials()->GetReferee()->GetPosition() + Vector3(0, 0, 1.7f);
        }
        Blow(1, refPos);
      }

      // 2027.53: ">=" once per stoppage. With "==" a restart time set to a tick already gone (a
      // replay closed early) never came: the match stood still after the whistle.
      if (match->GetActualTime_ms() >= buffer.prepareTime && preparedStop_ms != buffer.stopTime) {
        preparedStop_ms = buffer.stopTime;
        if (buffer.endPhase == true) {
          if (match->GetMatchPhase() == e_MatchPhase_PreMatch) {
            match->SetMatchPhase(e_MatchPhase_1stHalf);
          } else {
            // game over conditions
            if (IsResultFinal()) {
              match->GameOver();
              return;
            }
            match->sig_OnMatchPhaseChange(match);
          }
          buffer.endPhase = false;
        }

#ifdef __ANDROID__
        // 2027.33 preview check of the corner camera and guide: UFG_CORNER_TEST=<team> turns the
        // opening kick-off into a corner for that team (at the end it attacks).
        static const char* cornerTest = std::getenv("UFG_CORNER_TEST");
        if (cornerTest && buffer.desiredSetPiece == e_SetPiece_KickOff &&
            match->GetMatchTime_ms() < 1000) {
          buffer.teamID = std::clamp(std::atoi(cornerTest), 0, 1);
          buffer.desiredSetPiece = e_SetPiece_Corner;
          buffer.restartPos =
              Vector3(pitchHalfW * -match->GetTeam(buffer.teamID)->GetSide(), pitchHalfH, 0);
        }
        // 2027.55 the same for a throw-in: UFG_THROWIN_TEST=<team>.
        static const char* throwTest = std::getenv("UFG_THROWIN_TEST");
        if (throwTest && buffer.desiredSetPiece == e_SetPiece_KickOff &&
            match->GetMatchTime_ms() < 1000) {
          buffer.teamID = std::clamp(std::atoi(throwTest), 0, 1);
          buffer.desiredSetPiece = e_SetPiece_ThrowIn;
          buffer.restartPos = Vector3(4.f, pitchHalfH, 0);
          std::printf("[throwin-test] team %d\n", buffer.teamID);
          std::fflush(stdout);
        }
#endif
#ifdef __ANDROID__
        const auto tMode = ufg::training::GetMode();
        if (tMode != ufg::training::Mode::None &&
            buffer.desiredSetPiece == e_SetPiece_KickOff &&
            match->GetMatchTime_ms() < 1000) {
          const float toward = (match->GetTeam(0)->GetSide() < 0) ? 1.f : -1.f;
          const float goalX = pitchHalfW * toward;
          if (tMode == ufg::training::Mode::Penalty) {
            buffer.teamID = 0;
            buffer.desiredSetPiece = e_SetPiece_Penalty;
            buffer.restartPos = Vector3(goalX - toward * 11.f, 0.f, 0.f);
            PrepareSetPiece(e_SetPiece_Penalty);
          } else if (tMode == ufg::training::Mode::FreeKick) {
            buffer.teamID = 0;
            buffer.desiredSetPiece = e_SetPiece_FreeKick;
            buffer.restartPos = Vector3(goalX - toward * 22.f, 0.f, 0.f);
            PrepareSetPiece(e_SetPiece_FreeKick);
          } else if (tMode == ufg::training::Mode::Match) {
            PrepareSetPiece(e_SetPiece_KickOff);
          } else {
            // Passing, Dribbling, Shooting, FreePlay: skip kickoff reset & start instantly!
            match->ApplyTrainingFormation();
            buffer.active = false;
            match->StartPlay();
            match->SetMatchPhase(e_MatchPhase_1stHalf);
          }
        } else {
          PrepareSetPiece(buffer.desiredSetPiece);
        }
#else
        PrepareSetPiece(buffer.desiredSetPiece);
#endif
      }

      if (match->GetActualTime_ms() >= buffer.startTime && preparedStop_ms == buffer.stopTime &&
          startedStop_ms != buffer.stopTime) {
        startedStop_ms = buffer.stopTime;
        // blow whistle and wait for set piece taker to touch the ball
        Vector3 refPos(0, 0, 1.7f);
        if (match->GetOfficials() && match->GetOfficials()->GetReferee()) {
          refPos = match->GetOfficials()->GetReferee()->GetPosition() + Vector3(0, 0, 1.7f);
        }
        // Short "pip" for kick-offs, free kicks and penalties; throw-ins, corners and goal kicks
        // are taken without a whistle (2027.52).
        if (buffer.desiredSetPiece == e_SetPiece_KickOff ||
            buffer.desiredSetPiece == e_SetPiece_FreeKick ||
            buffer.desiredSetPiece == e_SetPiece_Penalty)
          Blow(0, refPos);
        match->StartPlay();
        match->StartSetPiece();
      }
    }
  }

  IssuePendingCautions();

  if (match->IsInSetPiece()) {
    // check if set piece has been taken
    if (buffer.taker->TouchAnim() && !buffer.taker->TouchPending()) {
      buffer.active = false;
      restart.Take(buffer.desiredSetPiece, buffer.indirect, buffer.taker->GetID(), match->GetActualTime_ms());
      buffer.indirect = buffer.whistled = false;
      match->StopSetPiece();
      match->GetTeam(0)->GetController()->PrepareSetPiece(e_SetPiece_None);
      match->GetTeam(1)->GetController()->PrepareSetPiece(e_SetPiece_None);
      afterSetPieceRelaxTime_ms = 400;
      foul.foulPlayer = 0;
      foul.foulType = 0;

      if (match->GetMatchPhase() == e_MatchPhase_PreMatch) {
        match->SetMatchPhase(e_MatchPhase_1stHalf);
      }
    }
  }

  if (afterSetPieceRelaxTime_ms > 0)
    afterSetPieceRelaxTime_ms -= 10;
}

void Referee::PrepareSetPiece(e_SetPiece setPiece) {
  // position players for set piece situation

  for (auto& watch : offside)
    watch.players.clear();
  restart = {};
  match->ResetSituation(buffer.restartPos);

  match->GetTeam(0)->GetController()->PrepareSetPiece(setPiece, buffer.teamID);
  match->GetTeam(1)->GetController()->PrepareSetPiece(setPiece, buffer.teamID);

  buffer.taker = match->GetTeam(buffer.teamID)->GetController()->GetPieceTaker();
}

void Referee::AlterSetPiecePrepareTime(unsigned long newTime_ms, unsigned long whistle_ms) {
  if (buffer.active) {
    // 2027.53: a card being shown is never cut short by an early restart.
    if (CardShowPending())
      newTime_ms = std::max(newTime_ms, match->GetActualTime_ms() + 1000);
    buffer.prepareTime = newTime_ms;
    buffer.startTime = buffer.prepareTime + whistle_ms;
  }
}

static bool relaxTestActive() { return std::getenv("UFG_OFFSIDE_RELAX") != nullptr; }

void Referee::BallTouched() {
  // check for offside player receiving the ball
  if (ufg::training::IsDrill()) {  // 2027.47: no offside in training drills
    for (auto& watch : offside)
      watch.players.clear();
    return;
  }

  int lastTouchTeamID = match->GetLastTouchTeamID();
  if (lastTouchTeamID == -1)
    return;  // shouldn't happen really ;)
  Player* toucher = match->GetTeam(lastTouchTeamID)->GetLastTouchPlayer();
  const bool accidental = match->GetTeam(lastTouchTeamID)->GetLastTouchType() == e_TouchType_Accidental;
  // 2027.60: the taker of a restart must not play the ball again before anybody else.
  if (match->IsInPlay() && !match->IsInSetPiece() && !buffer.active && toucher &&
      restart.Touch(toucher->GetID(), !accidental, match->GetActualTime_ms())) {
    foul.advantage = false;
    if (!CheckFoul()) {
      Stop(e_SetPiece_FreeKick, 1 - lastTouchTeamID, match->GetBall()->Predict(0).Get2D());
      buffer.indirect = true;
      match->SpamMessage(Localization::GetInstance().Translate("ingame_double_touch"));
    }
    return;
  }

  if (match->IsInPlay() && !match->IsInSetPiece() && buffer.active == false &&
      match->GetTeam(abs(lastTouchTeamID - 1))->GetActivePlayerCount() >
          1) {  // disable if only 1 player: that's debug mode with only keeper
    const float offsidePassLineX = offside[lastTouchTeamID].lineX;
    const unsigned long offsidePassTime_ms = offside[lastTouchTeamID].pass_ms;
    auto& offsidePlayers = offside[lastTouchTeamID].players;
    std::map<Player*, Vector3>::iterator playerIter = offsidePlayers.begin();
    while (playerIter != offsidePlayers.end()) {
      if (match->GetTeam(lastTouchTeamID)->GetLastTouchPlayer() == playerIter->first) {
        foul.advantage = false;
        if (!CheckFoul()) {
          // uooooga uooooga offside!
          match->StopPlay();
          buffer.desiredSetPiece = e_SetPiece_FreeKick;
          buffer.stopTime = match->GetActualTime_ms();
          buffer.prepareTime = match->GetActualTime_ms() + ufg::offside::kRestart_ms;
          buffer.startTime = buffer.prepareTime + 2000;
          // 2027.60: where he plays the ball, not where he stood when it was passed; and it is an
          // indirect free kick.
          buffer.restartPos = playerIter->first->GetPosition().Get2D();
          buffer.restartPos.coords[0] = clamp(buffer.restartPos.coords[0], -pitchHalfW + .3f, pitchHalfW - .3f);
          buffer.restartPos.coords[1] = clamp(buffer.restartPos.coords[1], -pitchHalfH + .3f, pitchHalfH - .3f);
          buffer.indirect = true;
          buffer.teamID = abs(lastTouchTeamID - 1);
          buffer.active = true;
          match->GetMatchData()->RecordOffside(lastTouchTeamID);  // 2027.33
          // 2027.44: the assistant who watches the defending team's line raises his flag (the
          // linesman at y < 0 follows team 1's line, the one at y > 0 team 0's - RefereeController).
          offsideFlagSide = abs(lastTouchTeamID - 1) == 1 ? -1 : 1;
          offsideFlagUntil_ms = match->GetActualTime_ms() + ufg::offside::kFlagUp_ms;
          // 2027.28: who was offside (the bare word looked like a random banner).
          // 2027.52: the line is the defenders' line at the moment of the pass, stored with the
          // attacker positions (it was measured at the call, when the defence had moved on).
          const float offsideLineNow = offsidePassLineX;
          const std::string offsideName = playerIter->first->GetPlayerData()
                                              ? playerIter->first->GetPlayerData()->GetLastName()
                                              : std::string();
          ufg::offside::Record(match->GetActualTime_ms(), offsidePassTime_ms, offsideLineNow,
                               playerIter->second.coords[0], playerIter->second.coords[1],
                               lastTouchTeamID, offsideFlagSide, offsideName);
          std::string text = Localization::GetInstance().Translate("ingame_offside");
          if (!offsideName.empty())
            text += ": " + offsideName;
          {
            char offBuf[48];
            snprintf(offBuf, sizeof(offBuf), " (+%.2f m)", std::fabs(playerIter->second.coords[0] - offsideLineNow));
            text += offBuf;
          }
          if (relaxTestActive())
            printf("UFG offside call at %lu ms (pass %lu) line=%.2f x=%.2f\n",
                   match->GetActualTime_ms(), offsidePassTime_ms, offsideLineNow,
                   playerIter->second.coords[0]);
          if (relaxTestActive())
            fflush(stdout);
          ufg::crash::Notef("offside at %lu ms team=%d line=%.2f x=%.2f",
                            match->GetActualTime_ms(), lastTouchTeamID, offsideLineNow,
                            playerIter->second.coords[0]);
          match->SpamMessage(text);
          break;
        } else
          break;
      }
      playerIter++;
    }
  }

  offside[lastTouchTeamID].players.clear();
  if (ufg::laws::PlayEndsOffside(accidental))
    offside[1 - lastTouchTeamID].players.clear();

  if (match->IsInPlay() &&
      (buffer.active == false ||
       !IsOffsideExemptRestart(buffer.desiredSetPiece))) {
    // check for offside players at moment of touch
    const float line = AI_GetOffsideLine(match, match->GetMentalImage(0), abs(lastTouchTeamID - 1));
    auto& offsidePlayers = offside[lastTouchTeamID].players;
    offside[lastTouchTeamID].lineX = line;  // 2027.52: for the call and its replay
    offside[lastTouchTeamID].pass_ms = match->GetActualTime_ms();
    std::vector<Player*> players;
    Team* team = match->GetTeam(lastTouchTeamID);
    match->GetTeam(lastTouchTeamID)->GetActivePlayers(players);
    for (unsigned int i = 0; i < players.size(); i++) {
      if (players.at(i) != team->GetLastTouchPlayer()) {
        // UFG_OFFSIDE_RELAX=<m> (preview checks of the offside replay only): flags attackers
        // up to that many metres onside, so a call comes within minutes.
        static const float relaxTest =
            std::getenv("UFG_OFFSIDE_RELAX") ? float(std::atof(std::getenv("UFG_OFFSIDE_RELAX"))) : 0.f;
        if (players.at(i)->GetPosition().coords[0] * team->GetSide() <
            line * team->GetSide() - 0.20 /*relax*/ + relaxTest) {
          offsidePlayers.insert(
              std::pair<Player*, Vector3>(players.at(i), players.at(i)->GetPosition()));
        }
      }
    }
  }
}

void Referee::TripNotice(Player* tripee, Player* tripper, int tackleType) {
  if (buffer.active || ufg::training::IsDrill())  // 2027.47: no fouls in training drills
    return;
  // 2027.43 diagnostics: UFG_FOUL_DEBUG=1 prints every contact the referee is told about and
  // whether it became a foul (who ran into whom, from behind, ball played).
  static const bool foulDebug = std::getenv("UFG_FOUL_DEBUG") != nullptr;
  const unsigned long debugFoulTime = foul.foulTime;
  struct DebugAtExit {
    const Referee* self; Player* tripee; Player* tripper; int type; unsigned long before; bool on;
    ~DebugAtExit() {
      if (!on || !tripee || !tripper || tripper->GetTeam() == tripee->GetTeam()) return;
      Match* m = self->match;
      const Vector3 toVictim = (tripee->GetPosition() - tripper->GetPosition()).Get2D().GetNormalized(0);
      const float charge = tripper->GetMovement().Get2D().GetDotProduct(toVictim);
      const float victimApproach = -tripee->GetMovement().Get2D().GetDotProduct(toVictim);
      const float behind = toVictim.GetDotProduct(tripee->GetDirectionVec().Get2D().GetNormalized(0));
      const float ballDist = (tripee->GetPosition() - m->GetBall()->Predict(0).Get2D()).GetLength();
      const bool called = self->foul.foulTime != before && self->foul.foulPlayer == tripper;
      std::printf("[foul] t=%lu type=%d %s tripper=%d%s victim=%d%s charge=%.2f victimApproach=%.2f "
                  "behind=%.2f ballDist=%.2f touch=%lums func=%d -> %s\n",
                  m->GetActualTime_ms(), type, called ? "CALLED" : "play-on", tripper->GetTeamID(),
                  tripper->GetTeam()->IsHumanControlled(tripper->GetID()) ? "(human)" : "",
                  tripee->GetTeamID(), tripee->GetTeam()->IsHumanControlled(tripee->GetID()) ? "(human)" : "",
                  charge, victimApproach, behind, ballDist,
                  m->GetActualTime_ms() - tripper->GetLastTouchTime_ms(),
                  int(tripper->GetCurrentFunctionType()),
                  called ? (self->foul.foulType >= 2 ? "card" : "foul") : "-");
      std::fflush(stdout);
    }
  } debugAtExit{this, tripee, tripper, tackleType, debugFoulTime, foulDebug};
  // 2027.43: body contacts and standing tackles (types 1-2) are judged by
  // GameplayTuning::JudgeContact - who initiated the contact, from which side, whether the ball
  // was played (Law 12 / UEFA guidance). Replaces the 2027 "charge from behind" rule and the
  // original "any contact during a tackle animation is a foul" rule, which penalised a pressing
  // player whenever the carrier ran into him or went down after a clean tackle.
  if (tackleType == 1 || tackleType == 2) {
    if (!foul.hasBeenProcessed || tripper->GetTeam()->GetID() == tripee->GetTeam()->GetID() ||
        !match->IsInPlay() || match->IsInSetPiece())
      return;
    const Vector3 ball = match->GetBall()->Predict(0);
    const Vector3 toVictim = (tripee->GetPosition() - tripper->GetPosition()).Get2D().GetNormalized(0);
    const e_FunctionType tripperFunction = tripper->GetCurrentFunctionType();
    const bool tackling = tripperFunction == e_FunctionType_Interfere || tripperFunction == e_FunctionType_Sliding;
    GameplayTuning::ContactFacts facts;
    facts.tripperApproach = tripper->GetMovement().Get2D().GetDotProduct(toVictim);
    facts.victimApproach = -tripee->GetMovement().Get2D().GetDotProduct(toVictim);
    facts.fromBehind = toVictim.GetDotProduct(tripee->GetDirectionVec().Get2D().GetNormalized(0));
    facts.victimBallDistance = (tripee->GetPosition() - ball.Get2D()).GetLength();
    // Played the ball: touched it just now, or his tackle is reaching a ball at his feet.
    facts.tripperPlayedBall = match->GetActualTime_ms() - tripper->GetLastTouchTime_ms() < 750 ||
        (tackling && tripper->TouchPending() && ball.coords[2] < 1.0f &&
         (tripper->GetPosition() - ball.Get2D()).GetLength() < 1.65f);
    facts.tackling = tackling;
    facts.hardKnock = (tackleType == 2) && tackling;
    const auto call = GameplayTuning::JudgeContact(facts);
    if (call == GameplayTuning::ContactCall::PlayOn)
      return;
    PreservePendingCaution();
    foul.foulType = call == GameplayTuning::ContactCall::Caution ? 2 : 1;
    foul.advantage = !(foul.foulType == 2 && tripper->GetCards() + pendingCautions.CountFor(tripper) >= 1);
    foul.foulPlayer = tripper;
    foul.foulVictim = tripee;
    foul.foulTime = match->GetActualTime_ms();
    foul.foulPosition = tripee->GetPosition();
    foul.hasBeenProcessed = false;
    foul.promising = IsPromisingAttack(tripee, tripper);
    // The player sees why play goes on (as broadcast football games do since FIFA 21).
    if (foul.advantage)
      match->SpamMessage(Localization::GetInstance().Translate("ingame_advantage"), 2000);
    return;
  } else if (tackleType == 3 && match->IsInPlay() && !match->IsInSetPiece() &&
             (foul.hasBeenProcessed || tripper != foul.foulPlayer) &&
             (tripper != foul.foulPlayer || foul.foulType == 0)) {  // sliding tackle

    if (match->GetActualTime_ms() - tripper->GetLastTouchTime_ms() > 600 &&
        tripper->GetCurrentFunctionType() == e_FunctionType_Sliding &&
        tripper->GetTeam()->GetID() != tripee->GetTeam()->GetID() &&
        (match->GetBall()->Predict(0) - tripee->GetPosition()).GetLength() < 8.0) {
      float severity = 1.0;
      if (tripper->TouchAnim() && tripper->GetTouchFrame() > 0) {
        severity = std::pow(clamp(fabs(tripper->GetTouchFrame() - tripper->GetCurrentFrame()) /
                                      float(tripper->GetTouchFrame()),
                                  0.0, 1.0),
                            0.7) *
                   0.5;
        severity +=
            NormalizedClamp((match->GetBall()->Predict(0) - tripper->GetTouchPos()).GetLength(),
                            0.0, 2.0) *
            0.5;
      }
      // from behind?
      severity += (tripee->GetPosition() - tripper->GetPosition())
                          .GetNormalized(0)
                          .GetDotProduct(tripee->GetDirectionVec()) *
                      0.5 +
                  0.5;

      // PES 5/6: raise threshold slightly so marginal sliding tackles don't
      // always result in a foul — physical play is part of the game.
      if (severity > 1.38) {
        // uooooga uooooga foul!
        // printf("sliding! %lu ms ago\n", match->GetActualTime_ms() -
        // tripper->GetLastTouchTime_ms());
        PreservePendingCaution();
        foul.foulType = 1;
        foul.advantage = true;
        foul.foulPlayer = tripper;
        foul.foulVictim = tripee;
        foul.foulTime = match->GetActualTime_ms();
        foul.foulPosition = tripee->GetPosition();
        foul.hasBeenProcessed = false;
        foul.promising = IsPromisingAttack(tripee, tripper);
        if (severity > 1.75) {
          foul.foulType = 2;
          // Avoid letting a player awaiting a second caution keep participating.
          if (tripper->GetCards() + pendingCautions.CountFor(tripper) >= 1)
            foul.advantage = false;
        }
        if (severity > 2.20) {
          foul.foulType = 3;
          foul.advantage = false;
        } else if (foul.advantage) {
          match->SpamMessage(Localization::GetInstance().Translate("ingame_advantage"), 2500);  // 2027.43: also in release
        }
      }
    }
  }
}

bool Referee::OffsideFlagRaised(float touchlineY) const {
  return offsideFlagSide != 0 && match->GetActualTime_ms() < offsideFlagUntil_ms &&
         (touchlineY < 0 ? -1 : 1) == offsideFlagSide;
}

bool Referee::CheckFoul() {
  bool penalty = false;
  if (foul.foulType != 0 && foul.foulVictim && foul.foulVictim->GetTeam()) {
    if (fabs(foul.foulPosition.coords[1]) < 20.15 - lineHalfW &&
        foul.foulPosition.coords[0] * -foul.foulVictim->GetTeam()->GetSide() >
            pitchHalfW - 16.5 + lineHalfW)
      penalty = true;
  }

  if (foul.advantage) {
    if (penalty) {
      foul.advantage = false;
    } else {
      const unsigned long advElapsed = match->GetActualTime_ms() >= foul.foulTime
                                           ? match->GetActualTime_ms() - foul.foulTime
                                           : 0UL;
      // Do not instantly cancel advantage during a normal pressing duel or loose bounce.
      const bool possessionLost = advElapsed >= 900UL && foul.foulVictim &&
          foul.foulVictim->GetTeam() &&
          foul.foulVictim->GetTeam()->GetFadingTeamPossessionAmount() < 0.35;
      const auto decision = GameplayTuning::EvaluateAdvantage(
          match->GetActualTime_ms(), foul.foulTime, possessionLost);
      if (decision == GameplayTuning::AdvantageDecision::PlayedOut) {
        if(foul.foulPlayer)match->GetMatchData()->RecordRefereeFoul(foul.foulPlayer->GetTeamID(),foul.foulPlayer->GetID(),foul.foulTime);
        CountFoul();
        PreservePendingCaution();
        foul.foulPlayer = nullptr;
        foul.foulVictim = nullptr;
        foul.foulType = 0;
        foul.advantage = false;
        foul.hasBeenProcessed = true;
      } else if (decision == GameplayTuning::AdvantageDecision::RecallFoul) {
        foul.advantage = false;
      }
    }
  }

  // UFG 2027 last-man foul (DOGSO): a foul that stops an attacker who is through on goal -
  // within 30 m of goal with no outfield defender left between him and the goal - is a red card
  // outside the box and at least a caution inside it.
  if (foul.foulType != 0 && foul.foulType < 3 && foul.advantage == false && !foul.hasBeenProcessed &&
      foul.foulVictim && foul.foulPlayer && foul.foulVictim->GetTeam()) {
    const float attackX = pitchHalfW * -foul.foulVictim->GetTeam()->GetSide();
    const Vector3 victim = foul.foulPosition;
    if (foul.foulVictim->GetTeam()->GetID() != foul.foulPlayer->GetTeam()->GetID() &&
        (match->GetBall()->Predict(0) - victim).Get2D().GetLength() < 6.0f &&
        (Vector3(attackX, 0, 0) - victim).Get2D().GetLength() < 30.0f) {
      bool covered = false;
      for (const auto& d : foul.foulPlayer->GetTeam()->GetAllPlayers()) {
        if (!d->IsActive() || d.get() == foul.foulPlayer || d->GetFormationEntry().role == e_PlayerRole_GK)
          continue;
        const Vector3 p = d->GetPosition();
        const bool goalSide = std::fabs(attackX - p.coords[0]) < std::fabs(attackX - victim.coords[0]);
        if (goalSide && std::fabs(p.coords[1] - victim.coords[1]) < 16.0f)
          covered = true;
      }
      if (!covered)
        foul.foulType = penalty ? std::max(foul.foulType, 2) : 3;
    }
  }
  if (foul.foulType != 0 && foul.advantage == false && !foul.hasBeenProcessed) {
    // 2027.60: a caution also for stopping a promising attack (in the box the penalty is enough)
    // and for the third foul of the same man.
    CountFoul();
    const char* reason = nullptr;
    if (foul.foulType == 1 && foul.foulPlayer) {
      if (foul.promising && !penalty)
        reason = "ingame_foul_tactical";
      else if (foulCount[foul.foulPlayer] >= ufg::laws::kPersistentFouls)
        reason = "ingame_foul_persistent";
      if (reason) {
        foul.foulType = 2;
        foulCount[foul.foulPlayer] = 0;
      }
    }
    if(foul.foulPlayer)match->GetMatchData()->RecordRefereeFoul(foul.foulPlayer->GetTeamID(),foul.foulPlayer->GetID(),foul.foulTime);
    match->StopPlay();
    if (!penalty) {
      buffer.desiredSetPiece = e_SetPiece_FreeKick;
      buffer.stopTime = match->GetActualTime_ms();
      buffer.prepareTime = match->GetActualTime_ms() + 2000;
      buffer.startTime = buffer.prepareTime + 2000;
      buffer.restartPos = foul.foulPosition;
      if (foul.foulPlayer)
        match->GetMatchData()->RecordFreeKick(1 - foul.foulPlayer->GetTeamID());  // 2027.33
    } else {
      buffer.desiredSetPiece = e_SetPiece_Penalty;
      buffer.stopTime = match->GetActualTime_ms();
      buffer.prepareTime = match->GetActualTime_ms() + 2000;
      buffer.startTime = buffer.prepareTime + 2000;
      buffer.restartPos =
          Vector3((pitchHalfW - 11.0) * foul.foulPlayer->GetTeam()->GetSide(), 0, 0);
    }
    buffer.teamID = foul.foulVictim->GetTeam()->GetID();
    buffer.active = true;
    // 2027.43: who committed it ("Нарушение - Rodri!"), so the player can see the call.
    std::string spamMessage = Localization::GetInstance().Translate("ingame_foul");
    if (foul.foulPlayer && foul.foulPlayer->GetPlayerData() &&
        !foul.foulPlayer->GetPlayerData()->GetLastName().empty())
      spamMessage += " - " + foul.foulPlayer->GetPlayerData()->GetLastName();
    spamMessage += "!";
    if (reason)
      spamMessage += " " + Localization::GetInstance().Translate(reason);
    // 2027.53: the banner here is the foul only. The card is booked and announced when the referee
    // holds it up (ProcessCards), not seconds before he gets there.
    if (foul.foulType >= 2)
      QueueCard(foul.foulPlayer, foul.foulType == 3);
    match->SpamMessage(spamMessage);
    if (ufg::shotstats::Enabled())
      std::printf("[law] t=%lu foul type %d %s%s\n", match->GetActualTime_ms(), foul.foulType, reason ? reason : "",
                  penalty ? " PENALTY" : "");

    foul.hasBeenProcessed = true;

    return true;
  }

  return false;
}

void Referee::Stop(e_SetPiece restart, int teamID, const Vector3& at, unsigned long prepare_ms) {
  match->StopPlay();
  buffer.desiredSetPiece = restart;
  buffer.stopTime = match->GetActualTime_ms();
  buffer.prepareTime = buffer.stopTime + prepare_ms;
  buffer.startTime = buffer.prepareTime + 2000;
  buffer.teamID = teamID;
  buffer.restartPos = Vector3(clamp(at.coords[0], -pitchHalfW, pitchHalfW), clamp(at.coords[1], -pitchHalfH, pitchHalfH), 0);
  buffer.indirect = buffer.whistled = false;
  if (restart == e_SetPiece_FreeKick) {
    // In the goal area of the others he goes back to its line.
    const bool attacking = buffer.restartPos.coords[0] * match->GetTeam(1 - teamID)->GetSide() > 0;
    buffer.restartPos.coords[0] = ufg::laws::FreeKickX(buffer.restartPos.coords[0],
                                                       buffer.restartPos.coords[1], pitchHalfW, attacking);
  }
  buffer.active = true;
  if (ufg::shotstats::Enabled())
    std::printf("[law] t=%lu restart %d for team %d at %.1f %.1f\n", match->GetActualTime_ms(), int(restart), teamID,
                buffer.restartPos.coords[0], buffer.restartPos.coords[1]);
}

ufg::laws::GoalCall Referee::JudgeGoal(int conceding) const {
  const bool own = restart.straight && match->GetPlayer(restart.taker)->GetTeamID() == conceding;
  return ufg::laws::JudgeGoal(restart.straight, restart.kind, restart.indirect, own);
}

void Referee::WatchKeeper() {
  Player* holder = match->IsInPlay() && !match->IsInSetPiece() ? match->GetBallRetainer() : nullptr;
  if (!holder || holder->GetFormationEntry().role != e_PlayerRole_GK) {
    keeperHolding = nullptr;
    return;
  }
  const unsigned long now = match->GetActualTime_ms();
  if (holder != keeperHolding) {
    keeperHolding = holder;
    keeperSince_ms = now;
    keeperCount = 0;
  }
  const unsigned long held = now - keeperSince_ms;
  const int count = ufg::laws::KeeperCount(held);
  if (count && count != keeperCount && holder->GetTeam()->IsHumanControlled(holder->GetID()))
    match->SpamMessage(Localization::GetInstance().Translate("ingame_keeper_count") + " " +
                           std::to_string(count), 1100);
  keeperCount = count;
  if (held < ufg::laws::kKeeperHold_ms || (holder->TouchAnim() && holder->TouchPending()))
    return;  // (his throw is on its way)
  keeperHolding = nullptr;
  const int team = holder->GetTeamID();
  const float y = holder->GetPosition().coords[1] < 0 ? -pitchHalfH : pitchHalfH;
  Stop(e_SetPiece_Corner, 1 - team, Vector3(pitchHalfW * holder->GetTeam()->GetSide(), y, 0));
  buffer.whistled = true;
  match->GetMatchData()->RecordCorner(1 - team);
  match->SpamMessage(Localization::GetInstance().Translate("ingame_keeper_time"), 3000);
}

bool Referee::IsPromisingAttack(Player* victim, Player* tripper) const {
  const float toward = -victim->GetTeam()->GetSide();
  const Vector3 at = victim->GetPosition();
  ufg::laws::AttackFacts facts;
  facts.towardGoal_mps = victim->GetMovement().coords[0] * toward;
  facts.beyondHalfway_m = at.coords[0] * toward;
  facts.ball_m = (match->GetBall()->Predict(0) - at).Get2D().GetLength();
  facts.covering = 0;
  for (const auto& d : tripper->GetTeam()->GetAllPlayers()) {
    if (!d->IsActive() || d.get() == tripper || d->GetFormationEntry().role == e_PlayerRole_GK)
      continue;
    const Vector3 p = d->GetPosition();
    if ((p.coords[0] - at.coords[0]) * toward > 0.f && std::fabs(p.coords[1] - at.coords[1]) < 18.f)
      facts.covering++;
  }
  return ufg::laws::StopsPromisingAttack(facts);
}

void Referee::CountFoul() {
  if (foul.foulPlayer)
    foulCount[foul.foulPlayer]++;
}

void Referee::PreservePendingCaution() {
  if (foul.foulType == 2 && !foul.hasBeenProcessed) {
    if(foul.foulPlayer)match->GetMatchData()->RecordRefereeFoul(foul.foulPlayer->GetTeamID(),foul.foulPlayer->GetID(),foul.foulTime);
    pendingCautions.Add(foul.foulPlayer);
    foul.hasBeenProcessed = true;
  }
}

void Referee::IssuePendingCautions() {
  // Resolve before the next restart, including goals and period breaks.
  // Keep the restart and current foul intact: the caution is a separate sanction.
  const auto cautions = pendingCautions.TakeAtStoppage(match->IsInPlay());
  if (match->IsInPlay())
    periodWhistle = false;
  if (cautions.empty())
    return;
  // 2027.31: no banner and no card at an end-of-period whistle (it stayed over the result screen).
  const bool periodEnd = periodWhistle || match->GetMatchTime_ms() >= match->GetPeriodEnd_ms();
  // 2027.53: at an ordinary stoppage the referee now walks over and shows the card he kept through
  // the advantage. After a goal the celebration has the stage: booked with the banner only.
  const bool show = !periodEnd && !match->IsGoalScored() && buffer.active && !buffer.endPhase &&
                    preparedStop_ms != buffer.stopTime;
  for (Player* offender : cautions) {
    if (show)
      QueueCard(offender, false);
    else
      BookCard({offender, false, offender->GetCards() >= 1}, match->GetActualTime_ms(), !periodEnd);
  }
}

bool Referee::IsResultFinal() const {
  if (!buffer.active || !buffer.endPhase)
    return false;
  // SetMatchPhase already moved on to the next phase at the whistle.
  if (match->GetMatchPhase() == e_MatchPhase_Penalties)
    return true;
  if (match->GetMatchPhase() != e_MatchPhase_1stExtraTime)
    return false;
#ifdef __ANDROID__
  if (!GetConfiguration()->GetBool("mobile_knockout_match", false))
    return true;
#endif
  return match->GetScore(0) != match->GetScore(1);
}

void Referee::QueueCard(Player* offender, bool red) {
  if (!offender)
    return;
  int booked = offender->GetCards();
  for (const CardJob& job : cardJobs)
    booked += job.offender == offender;
  cardJobs.push_back({offender, red, !red && booked >= 1});
}

void Referee::BookCard(const CardJob& job, unsigned long effectiveTime_ms, bool banner) {
  MatchData* data = match->GetMatchData();
  if (job.red) {
    job.offender->GiveRedCard(effectiveTime_ms);
    data->RecordCard(job.offender->GetTeamID(), true);  // 2027.33
  } else {
    job.offender->GiveYellowCard(effectiveTime_ms);
    data->RecordCard(job.offender->GetTeamID(), false);
    if (job.secondYellow)
      data->RecordCard(job.offender->GetTeamID(), true);
  }
  if (!banner)
    return;
  auto& locale = Localization::GetInstance();
  std::string text = locale.Translate(job.red ? "ingame_red_card" : "ingame_yellow_card");
  if (job.secondYellow)
    text += " + " + locale.Translate("ingame_red_card");
  if (job.offender->GetPlayerData())
    text += ": " + job.offender->GetPlayerData()->GetLastName();
  match->SpamMessage(text);
}

// 2027.53: one card after another; each is booked when it is held up, and the restart waits.
void Referee::ProcessCards() {
  const unsigned long now = match->GetActualTime_ms();
  if (!cards.Active() && !cardJobs.empty()) {
    const CardJob job = cardJobs.front();
    if (!buffer.active || preparedStop_ms == buffer.stopTime || !job.offender->IsActive()) {
      cardJobs.pop_front();
      BookCard(job, now, true);
    } else {
      cardOffender = job.offender;
      cards.Start(job.offender->GetID(), job.red, job.secondYellow, now);
#ifdef __ANDROID__
      // 2027.57: he is seen leaving the pitch, once per card and only when his recording is there.
      if (cards.SendsOff() && match->CanShowSentOff())
        cards.walkOff_ms = ufg::sentoff::Dark;
#endif
    }
  }
  if (cards.Active()) {
    const CardJob job = cardJobs.front();
    PlayerBase* referee =
        match->GetOfficials() ? static_cast<PlayerBase*>(match->GetOfficials()->GetReferee()) : nullptr;
    if (cards.phase == ufg::CardPhase::Leaving) {
      if (match->SentOffSkipped())
        cards.HurryWalk(now, ufg::sentoff::SkipClose);
      job.offender->SetCardEffective(cards.EffectiveAt_ms(now));
      cards.Update(now, 0.f, 1.f, false);
    } else if (!referee || (!job.offender->IsActive() && !cards.announced)) {
      cards.Finish();  // substituted from the pause menu meanwhile, or nobody to show it
    } else if (!job.offender->IsActive()) {
      cards.Update(now, 0.f, 1.f, true);  // sent off as the clip ended: only the pause is left
    } else {
      const Vector3 to = (job.offender->GetPosition() - referee->GetPosition()).Get2D();
      const Vector3 forward = referee->GetDirectionVec().Get2D().GetNormalized(Vector3(0, -1, 0));
      cards.Update(now, to.GetLength(), forward.GetDotProduct(to.GetNormalized(forward)),
                   referee->GetCurrentFunctionType() == e_FunctionType_Special);
    }
    if (cards.TakeAnnouncement(now))
      BookCard(job, cards.EffectiveAt_ms(now), true);
    if (cards.phase == ufg::CardPhase::Done && cards.leavingAt_ms) {
      buffer.prepareTime = cards.HoldRestart(buffer.prepareTime, now);
      buffer.startTime = buffer.prepareTime + 2600;
    }
    if (cards.Active()) {
      buffer.prepareTime = cards.HoldRestart(buffer.prepareTime, now);
      buffer.startTime = buffer.prepareTime + 2000;
    } else {
      cardJobs.pop_front();
      cardOffender = nullptr;
    }
    static const bool cardLog = std::getenv("UFG_FOUL_DEBUG") != nullptr;
    static ufg::CardPhase logged = ufg::CardPhase::None;
    if (cardLog && logged != cards.phase) {
      logged = cards.phase;
      std::printf("[card] t=%lu phase=%d offender=%d red=%d second=%d\n", now, int(cards.phase),
                  cards.offenderID, int(cards.isRed), int(cards.isSecondYellow));
      std::fflush(stdout);
    }
  }
  cardInHand.store(cards.CardInHand(now));
}

// ---------------------------------------------------------------------------------------------
// 2027.47 training drill director (Android). The owner: in the training hub there must be no
// referee, offside, scoreboard or match restarts. Free kicks and penalties loop: the swipe makes
// the chosen taker strike (real kick animation), the outcome is shown, the screen fades to black
// and the next attempt is built from the chosen spot - never a goal kick / kick-off / half time
// (those used to throw the player back into a new training session).
#ifdef __ANDROID__
namespace {
namespace tr = ufg::training;
constexpr unsigned long kTrainingResultMs = 1500, kTrainingFadeMs = 450,
                        kTrainingStartDelayMs = 250, kTrainingShotTimeoutMs = 4500;
float TrainingToward(Match* match) {
  return match->GetTeam(0)->GetSide() < 0 ? 1.f : -1.f;
}
void PublishTrainingSpot(const Vector3& spot, float goalX) {
  tr::gSpotX.store(spot.coords[0]);
  tr::gSpotY.store(spot.coords[1]);
  tr::gSpotDistance.store(std::hypot(goalX - spot.coords[0], spot.coords[1]));
}
}  // namespace

void Referee::TrainingPublishRoster() {
  std::vector<Player*> players;
  match->GetTeam(0)->GetActivePlayers(players);
  const bool penalty = tr::GetMode() == tr::Mode::Penalty;
  std::string roster;
  for (auto* p : players) {
    PlayerData* data = p->GetPlayerData();
    if (!data)
      continue;
    const e_PlayerRole role = p->GetFormationEntry().role;
    if (role == e_PlayerRole_GK && !penalty)
      continue;
    std::string name = data->GetLastName();
    if (name.empty())
      name = data->GetFirstName();
    for (char& c : name)
      if (c == '|' || c == ';' || c == '\n')
        c = ' ';
    const auto stat = [&](const char* key) {
      const float v = p->GetStat(key);
      return std::isfinite(v) ? int(std::lround(std::clamp(v, 0.f, 1.f) * 100.f)) : 0;
    };
    roster += std::to_string(p->GetID()) + "|" + name + "|" + GetRoleName(role) + "|" +
              std::to_string(stat("technical_shot")) + "|" +
              std::to_string(stat("physical_shotpower")) + ";";
  }
  std::lock_guard<std::mutex> lock(tr::gTextMutex);
  if (roster != tr::gRoster) {
    tr::gRoster = roster;
    tr::gRosterSerial.fetch_add(1);
  }
}

void Referee::TrainingEnterPlacement() {
  // Empty stadium: only the ball is drawn (Match::Put hides every body while gHideActors).
  match->StopSetPiece();
  match->StopPlay();
  buffer.active = false;
  trainingPlayStarted = false;
  tr::gHideActors.store(true);
  tr::gPlacementConfirm.store(false);
  tr::gSwipePending.store(false);
  float dx = 0.f, dy = 0.f;
  tr::TakePlacementDrag(dx, dy);  // drop a drag made before this screen
  match->ResetSituation(trainingSpot);
  match->GetBall()->SetPosition(trainingSpot + Vector3(0, 0, 0.11f));
}

void Referee::TrainingBuildShot(unsigned long now) {
  const float toward = TrainingToward(match), goalX = pitchHalfW * toward;
  const bool penalty = tr::GetMode() == tr::Mode::Penalty;
  const bool corner = tr::GetMode() == tr::Mode::Corner;
  tr::gHideActors.store(false);
  match->StopSetPiece();
  match->StopPlay();
  if (penalty) {
    trainingSpot = Vector3(goalX - toward * 11.f, 0.f, 0.f);
  } else if (corner) {
    // 2027.48 corner drill: from the flag gCornerSide ("Другой угол" flips it), both teams in
    // the box, taken with the match controls and the match corner guide.
    trainingSpot = Vector3(goalX, pitchHalfH * (tr::gCornerSide.load() < 0 ? -1.f : 1.f), 0.f);
  } else {
    float x = trainingSpot.coords[0], y = trainingSpot.coords[1];
    tr::ClampFreeKickSpot(x, y, toward, pitchHalfW, pitchHalfH);
    trainingSpot = Vector3(x, y, 0.f);
  }
  PublishTrainingSpot(trainingSpot, goalX);
  buffer.teamID = 0;
  buffer.desiredSetPiece =
      penalty ? e_SetPiece_Penalty : corner ? e_SetPiece_Corner : e_SetPiece_FreeKick;
  buffer.restartPos = trainingSpot;
  buffer.endPhase = false;
  PrepareSetPiece(buffer.desiredSetPiece);  // TeamAIController uses tr::gTakerId for the taker
  trainingBuiltTaker = tr::gTakerId.load();
  if (buffer.taker) {
    match->GetTeam(0)->ForceHumanSelect(buffer.taker);
    std::string name = buffer.taker->GetPlayerData() ? buffer.taker->GetPlayerData()->GetLastName()
                                                     : std::string();
    std::lock_guard<std::mutex> lock(tr::gTextMutex);
    tr::gTakerName = name;
  }
  buffer.active = true;
  buffer.stopTime = now;
  buffer.prepareTime = now;
  buffer.startTime = now + kTrainingStartDelayMs;
  trainingPlayStarted = false;
  trainingKeeperTouched = trainingWallTouched = false;
  tr::gSwipePending.store(false);
  TrainingPublishRoster();
}

void Referee::TrainingResetExercise() {
  // Passing / dribbling / shooting / free play: ball and players back to the start of the drill.
  match->StopSetPiece();
  buffer.active = false;
  match->ResetSituation(Vector3(0));
  match->ApplyTrainingFormation(false);
  match->StartPlay();
  const Vector3 ball = match->GetBall()->Predict(0).Get2D();
  if (Player* nearest = AI_GetClosestPlayer(match->GetTeam(0), ball, false))
    match->GetTeam(0)->ForceHumanSelect(nearest);
  trainingResetAt = 0;
}

bool Referee::ProcessTrainingDrill() {
  if (!tr::IsDrill())
    return false;
  const unsigned long now = match->GetActualTime_ms();
  const auto mode = tr::GetMode();
  // Free kick / penalty (swipe) and corners (match controls) run the set-piece loop.
  const bool swipe = tr::IsSetPieceLoop();
  const float toward = TrainingToward(match), goalX = pitchHalfW * toward;
  for (auto& watch : offside)
    watch.players.clear();
  restart = {};
  foul.foulPlayer = nullptr;
  foul.foulType = 0;
  foul.advantage = false;
  foul.hasBeenProcessed = true;
  buffer.endPhase = false;

  if (!trainingStarted) {
    if (now < buffer.prepareTime)
      return true;
    trainingStarted = true;
    if (match->GetMatchPhase() == e_MatchPhase_PreMatch)
      match->SetMatchPhase(e_MatchPhase_1stHalf);
    tr::ResetShotLoop();
    TrainingPublishRoster();
    if (!swipe) {
      TrainingResetExercise();
      return true;
    }
    trainingSpot = Vector3(goalX - toward * (mode == tr::Mode::Penalty ? 11.f : 22.f), 0.f, 0.f);
    PublishTrainingSpot(trainingSpot, goalX);
    if (mode == tr::Mode::FreeKick) {
      TrainingEnterPlacement();  // first choose where the free kick is taken
    } else {
      TrainingBuildShot(now);
    }
    tr::gFade.store(1.f);
    trainingPhase = int(tr::Phase::FadeIn);
    trainingPhaseStart = now;
    tr::gPhase.store(trainingPhase);
    return true;
  }

  if (!swipe) {
    // Endless exercise: the ball over a line, in a goal or in the keeper's hands -> reset.
    if (!match->IsInPlay())
      match->StartPlay();
    const Vector3 ball = match->GetBall()->Predict(0);
    Player* keeper = match->GetTeam(1)->GetGoalie();
    const bool keeperHolds = keeper && match->GetBallRetainer() == keeper &&
                             keeper->GetPossessionDuration_ms() > 900;
    const bool out = std::fabs(ball.coords[0]) > pitchHalfW + 0.5f ||
                     std::fabs(ball.coords[1]) > pitchHalfH + 0.5f;
    if (tr::gRepositionRequest.exchange(false))  // "Вернуть мяч"
      trainingResetAt = now;
    if (trainingResetAt == 0 && (out || keeperHolds)) {
      const bool goal = out && ball.coords[0] * goalX > 0.f &&
                        std::fabs(ball.coords[1]) < goalHalfWidth && ball.coords[2] < goalHeight;
      if (mode == tr::Mode::Shooting || mode == tr::Mode::FreePlay) {
        tr::gShots.fetch_add(1);
        if (goal)
          tr::gGoals.fetch_add(1);
        tr::gLastResult.store(int(goal ? tr::ShotResult::Goal
                                       : keeperHolds ? tr::ShotResult::Saved
                                                     : tr::ShotResult::Missed));
      }
      trainingResetAt = now + 1400;
    }
    if (trainingResetAt != 0 && now >= trainingResetAt)
      TrainingResetExercise();
    return true;
  }

  // ---- free kick / penalty / corner loop ----
  const auto phase = static_cast<tr::Phase>(trainingPhase);
  auto go = [&](tr::Phase next) {
    trainingPhase = int(next);
    trainingPhaseStart = now;
    tr::gPhase.store(trainingPhase);
  };
  auto fadeTo = [&](tr::Phase afterFade) {
    trainingAfterFade = int(afterFade);
    go(tr::Phase::FadeOut);
  };
  const float phaseT = float(now - trainingPhaseStart) / float(kTrainingFadeMs);

  // Start the prepared set piece (the taker waits for the swipe).
  if (buffer.active && !trainingPlayStarted && !tr::gHideActors.load() && now >= buffer.startTime &&
      (phase == tr::Phase::FadeIn || phase == tr::Phase::Ready)) {
    match->StartPlay();
    match->StartSetPiece();
    trainingPlayStarted = true;
  }

  switch (phase) {
    case tr::Phase::FadeOut:
      tr::gFade.store(std::clamp(phaseT, 0.f, 1.f));
      if (phaseT >= 1.f) {
        if (static_cast<tr::Phase>(trainingAfterFade) == tr::Phase::Placement)
          TrainingEnterPlacement();
        else
          TrainingBuildShot(now);
        go(tr::Phase::FadeIn);
      }
      break;
    case tr::Phase::FadeIn:
      tr::gFade.store(std::clamp(1.f - phaseT, 0.f, 1.f));
      if (phaseT >= 1.f) {
        tr::gFade.store(0.f);
        go(tr::gHideActors.load() ? tr::Phase::Placement : tr::Phase::Ready);
      }
      break;
    case tr::Phase::Placement: {
      match->StopPlay();
      float dx = 0.f, dy = 0.f;
      tr::TakePlacementDrag(dx, dy);
      // 2027.48: the placement camera (match.cpp) follows the ball from 17 m up, looking at the
      // goal: finger right = screen right = world -y * toward, finger up = towards the goal.
      // About 16 m of pitch per screen height and 28 m per screen width: the pitch slides
      // under the finger as the ball is pushed.
      float x = trainingSpot.coords[0] - dy * 16.f * toward;
      float y = trainingSpot.coords[1] - dx * 28.f * toward;
      tr::ClampFreeKickSpot(x, y, toward, pitchHalfW, pitchHalfH);
      trainingSpot = Vector3(x, y, 0.f);
      match->GetBall()->SetPosition(trainingSpot + Vector3(0, 0, 0.11f));
      PublishTrainingSpot(trainingSpot, goalX);
      tr::gSpotValid.store(true);
      if (tr::gPlacementConfirm.exchange(false))
        fadeTo(tr::Phase::Ready);
      break;
    }
    case tr::Phase::Ready: {
      if (tr::gRepositionRequest.exchange(false)) {
        if (mode == tr::Mode::FreeKick) {
          fadeTo(tr::Phase::Placement);
        } else {
          fadeTo(tr::Phase::Ready);  // penalty: rebuild the kick; corner: the other flag
        }
        break;
      }
      if (tr::gTakerId.load() != trainingBuiltTaker) {  // another taker was picked
        fadeTo(tr::Phase::Ready);
        break;
      }
      if (!match->IsInSetPiece())
        break;
      // The taker struck the ball (his kick animation touched it) - or, as a fallback, the ball
      // was set moving some other way: the set piece is over, the keeper and the wall react.
      const bool touched = buffer.taker && buffer.taker->TouchAnim() && !buffer.taker->TouchPending();
      const bool moving = match->GetBall()->GetMovement().GetLength() > 3.f;
      if (touched || moving) {
        buffer.active = false;
        match->StopSetPiece();
        match->GetTeam(0)->GetController()->PrepareSetPiece(e_SetPiece_None);
        match->GetTeam(1)->GetController()->PrepareSetPiece(e_SetPiece_None);
        afterSetPieceRelaxTime_ms = 400;
        trainingShotTime = now;
        trainingKeeperTouched = trainingWallTouched = false;
        tr::gShots.fetch_add(1);
        go(tr::Phase::Flight);
      }
      break;
    }
    case tr::Phase::Flight: {
      Ball* ballObj = match->GetBall();
      const Vector3 ball = ballObj->Predict(0);
      Player* keeper = match->GetTeam(1)->GetGoalie();
      if (match->GetLastTouchTeamID() == 1) {
        Player* last = match->GetTeam(1)->GetLastTouchPlayer();
        if (last && last == keeper)
          trainingKeeperTouched = true;
        else if (last)
          trainingWallTouched = true;
      }
      if (keeper && match->GetBallRetainer() == keeper)
        trainingKeeperTouched = true;
      const unsigned long flight = now - trainingShotTime;
      if (mode == tr::Mode::Corner) {
        // The corner is played on: it ends with a goal, the ball out, the keeper holding it, a
        // defender in control or the ball cleared far from the box.
        Player* holder = match->GetBallRetainer();
        const bool goal = ball.coords[0] * toward > pitchHalfW &&
                          std::fabs(ball.coords[1]) < goalHalfWidth && ball.coords[2] < goalHeight;
        const bool out = std::fabs(ball.coords[0]) > pitchHalfW + 0.3f ||
                         std::fabs(ball.coords[1]) > pitchHalfH + 0.3f;
        const bool keeperHolds = keeper && holder == keeper && flight > 400;
        const bool defended = holder && holder != keeper && holder->GetTeamID() == 1 &&
                              holder->GetPossessionDuration_ms() > 700;
        const bool cleared = std::fabs(goalX - ball.coords[0]) > 34.f;
        tr::ShotResult r = tr::ShotResult::None;
        if (goal)
          r = tr::ShotResult::Goal;
        else if (keeperHolds)
          r = tr::ShotResult::Saved;
        else if (flight > 600 && (out || defended || cleared || flight > 9000))
          r = tr::ShotResult::Missed;
        if (r != tr::ShotResult::None) {
          tr::gLastResult.store(int(r));
          if (r == tr::ShotResult::Goal)
            tr::gGoals.fetch_add(1);
          go(tr::Phase::Result);
        }
        break;
      }
      const bool settled = (flight > 1500 && ballObj->GetMovement().GetLength() < 1.5f) ||
                           flight > kTrainingShotTimeoutMs ||
                           (keeper && match->GetBallRetainer() == keeper && flight > 500);
      const tr::ShotResult result = tr::ClassifyBall(
          ball.coords[0], ball.coords[1], ball.coords[2], goalX, pitchHalfW, pitchHalfH,
          goalHalfWidth, goalHeight, trainingKeeperTouched, trainingWallTouched, settled);
      if (result != tr::ShotResult::None) {
        tr::gLastResult.store(int(result));
        if (result == tr::ShotResult::Goal)
          tr::gGoals.fetch_add(1);
        go(tr::Phase::Result);
      }
      break;
    }
    case tr::Phase::Result:
      if (now - trainingPhaseStart >= kTrainingResultMs) {
        match->StopPlay();
        // Free kick: after every shot back to the empty stadium, the ball where it was - drag it
        // somewhere else or confirm the same spot. Penalty: straight to the next kick.
        tr::gRepositionRequest.store(false);
        fadeTo(mode == tr::Mode::FreeKick ? tr::Phase::Placement : tr::Phase::Ready);
      }
      break;
    default:
      go(tr::Phase::Ready);
      break;
  }
  return true;
}
#else
bool Referee::ProcessTrainingDrill() { return false; }
void Referee::TrainingBuildShot(unsigned long) {}
void Referee::TrainingEnterPlacement() {}
void Referee::TrainingResetExercise() {}
void Referee::TrainingPublishRoster() {}
#endif
