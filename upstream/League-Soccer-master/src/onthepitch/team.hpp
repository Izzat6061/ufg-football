// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#ifndef _HPP_TEAM
#define _HPP_TEAM

#include <memory>
#include "../data/teamdata.hpp"
#include "humangamer.hpp"
#include "player/player.hpp"
#include "mobilethroughpass.hpp"
#include "teamAIcontroller.hpp"

class Match;

class Team {
public:
  Team(int id, Match* match, TeamData* teamData);
  virtual ~Team();

  void Exit();

  void InitPlayers(boost::intrusive_ptr<Node> fullbodyNode,
                   std::map<Vector3, Vector3>& colorCoords);

  Match* GetMatch() { return match; }
  TeamAIController* GetController() { return teamController.get(); }
  boost::intrusive_ptr<Node> GetSceneNode() { return teamNode; }

  int GetID() const { return id; }
  signed int GetSide();
  TeamData* GetTeamData() { return teamData; }

  Player* GetPlayer(int playerID);
  PlayerData* GetPlayerData(int playerID);
  FormationEntry GetFormationEntry(int playerID);
  void SetFormationEntry(int playerID, FormationEntry entry);
  const std::vector<std::unique_ptr<Player>>& GetAllPlayers() { return players; }
  void GetAllPlayers(std::vector<Player*>& allPlayers) {
    for (auto& p : players) {
      allPlayers.push_back(p.get());
    }
  }
  void GetActivePlayers(std::vector<Player*>& activePlayers);
  int GetActivePlayerCount() const { return activePlayerCount; }

  unsigned int GetHumanGamerCount() const { return static_cast<unsigned int>(humanGamers.size()); }
  std::vector<HumanGamer*> GetHumanGamers() const;
  void AddHumanGamer(IHIDevice* hid, e_PlayerColor color);
  void DeleteHumanGamers();
  e_PlayerColor GetPlayerColor(int playerID);
  bool IsHumanControlled(int playerID);
  // Footballer career: the human always controls this player (match player ID, -1 = off).
  void SetLockedPlayerID(int playerID) { lockedPlayerID = playerID; }
  int GetLockedPlayerID() const { return lockedPlayerID; }

  bool HasPossession() const;
  bool HasUniquePossession() const;
  int GetTimeNeededToGetToBall_ms() const;
  signed int GetBestPossessionPlayerID();
  Player* GetDesignatedTeamPossessionPlayer() { return designatedTeamPossessionPlayer; }
  Player* GetBestPossessionPlayer();
  float GetTeamPossessionAmount() const;
  float GetFadingTeamPossessionAmount() const;
  void SetFadingTeamPossessionAmount(float value);

  void SetLastTouchPlayer(Player* player, e_TouchType touchType = e_TouchType_Intentional_Kicked);
  Player* GetLastTouchPlayer(e_TouchType touchType) const { return lastTouchPlayers[touchType]; }
  Player* GetLastTouchPlayer() const { return lastTouchPlayer; }
  unsigned long GetLastTouchTime_ms() {
    return lastTouchPlayer ? lastTouchPlayer->GetLastTouchTime_ms() : 0;
  }
  e_TouchType GetLastTouchType() { return lastTouchType; }
  float GetLastTouchBias(int decay_ms, unsigned long time_ms = 0) {
    return lastTouchPlayer ? lastTouchPlayer->GetLastTouchBias(decay_ms, time_ms) : 0;
  }

  void ResetSituation(const Vector3& focusPos);

  // Mobile overlays begin only at an actual native pass contact.
  void NotifyMobilePass(Player* passer,Player* receiver);
  void CancelMobileReception(){mobileReceiver=-1;}
  Player* GetMobileIncomingPlayer();
  unsigned long GetMobilePassStamp() const{return mobilePassStamp;}
  Vector3 MobileReceptionVelocity(Player* receiver);
  // 2027.60 the run onto a through ball (mobilethroughpass.hpp). The mate sets off while the passer
  // is still swinging his leg and goes on to the ball, whoever steers him.
  void OrderMobileThrough(Player* passer, Player* runner, const Vector3& target);
  void KickedMobileThrough(Player* passer, Player* runner, const Vector3& target, float seconds);
  ufg::ThroughRun MobileThroughRun(Player* player);

  void HumanGamersSelectAnyone();

  void SelectPlayer(Player* player);
  void DeselectPlayer(Player* player);
  // 2027.57: he has left the pitch: nothing in the team points to him any more.
  void ForgetPlayer(Player* gone);
  // 2027.47 training: the touch player always gets the chosen set-piece taker, whatever the
  // player-switch setting (otherwise the CPU took the free kick "by itself").
  void ForceHumanSelect(Player* player) {
    if (!player || humanGamers.empty())
      return;
    humanGamers.at(0)->SetSelectedPlayerID(player->GetID());
    designatedTeamPossessionPlayer = player;
  }

  void RelaxFatigue(float howMuch);

  void Process();
  void PreparePutBuffers(unsigned long snapshotTime_ms);
  void FetchPutBuffers(unsigned long putTime_ms);
  void Put();
  void Put2D();
  void Hide2D();

  void UpdatePossessionStats();
  void UpdateSwitch();

  Player* GetGoalie();

  void SetKitNumber(int num);

  // UFG_MOBILE_LINEUP_BEGIN
  bool SwapMobileLineup(int firstID,int secondID,boost::intrusive_ptr<Node> fullbody,
                       std::map<Vector3,Vector3>& colors);
  int GetMobileSubstitutions() const { return mobileSubstitutions; }
  bool MobilePlayerRetired(int databaseID) const {
    for(int id:mobileRetired)if(id==databaseID)return true;return false;
  }
  // UFG_MOBILE_LINEUP_END

protected:
  int mobileReceiver=-1,mobilePasser=-1;
  unsigned long mobilePassStamp=0;
  int throughRunner=-1,throughPasser=-1;
  Vector3 throughTarget=Vector3(0);
  unsigned long throughUntil=0,throughKicked=0;  // match time; 0: the ball is not away yet
  // UFG_MOBILE_LINEUP_BEGIN
  int mobileSubstitutions=0;
  std::vector<int> mobileRetired;
  // UFG_MOBILE_LINEUP_END
  int id;
  Match* match;
  TeamData* teamData;

  bool hasPossession;
  int timeNeededToGetToBall_ms;
  Player* designatedTeamPossessionPlayer;
  int lockedPlayerID = -1;
  bool keeperHandedToHuman = false;  // 2027.26: see UpdateSwitch / keeperthrow.hpp

  float teamPossessionAmount;
  float fadingTeamPossessionAmount;

  std::unique_ptr<TeamAIController> teamController;

  std::vector<std::unique_ptr<Player>> players;
  int activePlayerCount;

  boost::intrusive_ptr<Node> teamNode;
  boost::intrusive_ptr<Node> playerNode;

  std::vector<std::unique_ptr<HumanGamer>> humanGamers;

  // humanGamers index whose turn it is
  // begin() == due next
  std::list<int> switchPriority;

  Player* lastTouchPlayers[e_TouchType_SIZE];
  Player* lastTouchPlayer;
  e_TouchType lastTouchType;

  boost::intrusive_ptr<Resource<Surface>> kit;
};

#endif
