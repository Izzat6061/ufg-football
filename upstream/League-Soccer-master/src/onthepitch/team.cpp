// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "assetexists.hpp"
#include <cmath>
#include "base/sdl_surface.hpp"
#include "team.hpp"

#include "../gamedefines.hpp"
#include "../main.hpp"
#include "../utils.hpp"
#include "AIsupport/AIfunctions.hpp"
#include "managers/resourcemanagerpool.hpp"
#include "match.hpp"
#include "playercontrolsettings.hpp"
#include "mobilecontrol.hpp"
#include "mobilestates.hpp"
#include "keeperthrow.hpp"
#include "mobilepassassist.hpp"

namespace {
// 2026.21.7: clubs imported from the 2026 data (Barcelona, Real Madrid, ...) have club colours
// but no kit texture. Every such side used to fall back to plain white (home) / black (away),
// so Barcelona played in white. Without a kit file, build one from the club colours:
// kit 1 = colour 1 shirt, kit 2 = colour 2 (or a contrasting fallback); shorts a shade darker.
boost::intrusive_ptr<Resource<Surface>> FetchClubKit(TeamData* data, int num, int teamID) {
  auto manager = ResourceManagerPool::GetInstance().GetManager<Surface>(e_ResourceType_Surface);
  const std::string file =
      data->GetKitUrl() + "_kit_" + (num < 10 ? "0" : "") + int_to_str(num) + ".png";
  if (!data->GetKitUrl().empty() && ufg::AssetExists(file))
    return manager->Fetch(file);
  Vector3 c1 = data->GetColor1(), c2 = data->GetColor2();
  const bool unset = c1.GetDistance(Vector3(0, 0, 0)) < 1.f && c2.GetDistance(Vector3(255)) < 1.f;
  if (unset)
    c1 = teamID == 0 ? Vector3(236, 238, 240) : Vector3(28, 30, 36);
  Vector3 shirt = c1;
  if (num != 1) {
    shirt = c2;
    if (shirt.GetDistance(c1) < 90.f || unset) {
      const float l = c1.coords[0] * .3f + c1.coords[1] * .59f + c1.coords[2] * .11f;
      shirt = l > 128 ? Vector3(24, 28, 44) : Vector3(238, 240, 242);
    }
  }
  const float sl = shirt.coords[0] * .3f + shirt.coords[1] * .59f + shirt.coords[2] * .11f;
  const Vector3 shorts = sl > 200 ? shirt * .94f : shirt * .80f;
  const std::string name = "ufg_club_kit_" + int_to_str(data->GetDatabaseID()) + "_" +
                           int_to_str(num) + "_" + int_to_str(int(shirt.coords[0])) + "_" +
                           int_to_str(int(shirt.coords[1])) + "_" + int_to_str(int(shirt.coords[2]));
  bool exists = false;
  auto kit = manager->Fetch(name, false, exists, true);
  if (!exists) {
    // 2027: woven fabric like the licensed kits (soft diamond weave, +-5%), not a flat fill.
    const int size = 128;
    SDL_Surface* out = CreateSDLSurface(size, size);
    for (int y = 0; y < size; y++)
      for (int x = 0; x < size; x++) {
        const Vector3& c = y < size * .56f ? shirt : shorts;
        const float u = x * 6.2831853f / 32.f, v = y * 6.2831853f / 32.f;
        const float weave = 1.f + .05f * std::cos(u + v) * std::cos(u - v);
        auto channel = [&](int k) { return Uint8(clamp(c.coords[k] * weave, 0.f, 255.f)); };
        sdl_putpixel(out, x, y, SDL_MapRGBA(out->format, channel(0), channel(1), channel(2), 255));
      }
    kit->GetResource()->SetData(out);
  }
  return kit;
}
}  // namespace

Team::Team(int id, Match* match, TeamData* teamData) : id(id), match(match), teamData(teamData) {
  assert(id == 0 || id == 1);
  assert(teamData->GetPlayerNum() >= playerNum);  // does team have enough players?

  teamNode = boost::intrusive_ptr<Node>(new Node("team node #" + int_to_str(id)));
  teamNode->SetLocalMode(e_LocalMode_Absolute);
  match->GetDynamicNode()->AddNode(teamNode);

  teamController = std::make_unique<TeamAIController>(this);

  timeNeededToGetToBall_ms = 100;
  hasPossession = false;

  teamPossessionAmount = 1.0;
  fadingTeamPossessionAmount = 1.0;

  for (unsigned int i = 0; i < e_TouchType_SIZE; i++) {
    lastTouchPlayers[i] = 0;
  }
  lastTouchPlayer = 0;
  lastTouchType = e_TouchType_None;
}

Team::~Team() {}

// UFG_MOBILE_LINEUP_BEGIN
bool Team::SwapMobileLineup(int firstID,int secondID,boost::intrusive_ptr<Node> fullbody,
                            std::map<Vector3,Vector3>& colors) {
  if(!match->GetPause()||firstID==secondID)return false;
  int a=-1,b=-1;
  for(size_t i=0;i<players.size();++i){const int db=players[i]->GetPlayerData()->GetDatabaseID();if(db==firstID)a=int(i);if(db==secondID)b=int(i);}
  if(a<0||b<0||MobilePlayerRetired(firstID)||MobilePlayerRetired(secondID))return false;
  bool activeA=players[a]->IsActive(),activeB=players[b]->IsActive();
  if((a<playerNum)!=activeA||(b<playerNum)!=activeB)return false; // sent off players cannot return
  if(activeA!=activeB&&mobileSubstitutions>=5)return false;
  Vector3 outgoingPosition;
  bool substitution=activeA!=activeB;
  if(substitution){
    if(!activeA){std::swap(a,b);std::swap(firstID,secondID);}
    outgoingPosition=players[a]->GetPosition();
    players[a]->Deactivate();
  }
  teamData->SwitchPlayers(firstID,secondID);
  std::swap(players[a],players[b]); // keep live vector and TeamData indexes aligned
  if(substitution){
    auto incomingKit=GetFormationEntry(players[a]->GetID()).role==e_PlayerRole_GK?
      ResourceManagerPool::GetInstance().GetManager<Surface>(e_ResourceType_Surface)->Fetch("media/objects/players/textures/goalie_kit.png"):
      FetchClubKit(teamData,GetMenuTask()->GetTeamKitNum(id),id);
    players[a]->Activate(playerNode,fullbody,colors,incomingKit,match->GetAnimCollection());
    players[a]->CastHumanoid()->ResetPosition(outgoingPosition,match->GetBall()->Predict(0));
    mobileRetired.push_back(firstID);++mobileSubstitutions;
    if(designatedTeamPossessionPlayer==players[b].get())designatedTeamPossessionPlayer=players[a].get();
    ForgetPlayer(players[b].get());
    HumanGamersSelectAnyone();
  }
  if(players[a]->IsActive())players[a]->SetDynamicFormationEntry(GetFormationEntry(players[a]->GetID()));
  if(players[b]->IsActive())players[b]->SetDynamicFormationEntry(GetFormationEntry(players[b]->GetID()));
  return true;
}
// UFG_MOBILE_LINEUP_END

void Team::Exit() {
  Hide2D();

  for (auto& humanGamer : humanGamers) {
    // std::unique_ptr will delete humanGamer
  }
  humanGamers.clear();
  for (auto& player : players) {
    // std::unique_ptr will delete player
  }
  players.clear();

  teamController.reset();

  playerNode->Exit();
  playerNode.reset();

  match->GetDynamicNode()->DeleteNode(teamNode);
}

void Team::InitPlayers(boost::intrusive_ptr<Node> fullbodyNode,
                       std::map<Vector3, Vector3>& colorCoords) {
  // first, load 1 instance of a player

  Log(e_Notice, "Team", "InitPlayers", "Loading player template instance");

  ObjectLoader loader;
  playerNode = loader.LoadObject(GetScene3D(), "media/objects/players/player.object");
  playerNode->SetName("player");
  playerNode->SetLocalMode(e_LocalMode_Absolute);

  activePlayerCount = playerNum;

  Log(e_Notice, "Team", "Team", "Creating players");

  // load all players in the team, even the players who sit on the bench. aww.
  for (int i = 0; i < static_cast<int>(teamData->GetPlayerNum()); i++) {
    PlayerData* playerData = teamData->GetPlayerData(i);
    auto playerPtr = std::make_unique<Player>(this, playerData);
    Player* player = playerPtr.get();
    // Add the player to 'players' before Activate(), since Activate() (via
    // Player::GetFormationEntry() -> Team::GetFormationEntry(playerID)) looks
    // the player up by scanning this same vector.
    players.push_back(std::move(playerPtr));

    if (i < activePlayerCount) {
      // activate playerCount players (the starting eleven, usually)
      if (teamData->GetFormationEntry(i).role != e_PlayerRole_GK)
        kit = FetchClubKit(teamData, GetMenuTask()->GetTeamKitNum(GetID()), GetID());
      else
        kit = ResourceManagerPool::GetInstance()
                  .GetManager<Surface>(e_ResourceType_Surface)
                  ->Fetch("media/objects/players/textures/goalie_kit.png");
      player->Activate(playerNode, fullbodyNode, colorCoords, kit, match->GetAnimCollection());
    }
  }

  designatedTeamPossessionPlayer = players.at(0).get();
}

signed int Team::GetSide() {
  signed int side;
  if (id == 0)
    side = -1;
  else
    side = 1;

  // -1 == left, 1 == right
  e_MatchPhase phase = match->GetMatchPhase();
  if (phase == e_MatchPhase_2ndHalf || phase == e_MatchPhase_2ndExtraTime)
    side *= -1;

  return side;
}

Player* Team::GetPlayer(int player_id) {
  for (auto& player : players) {
    if (player->GetID() == player_id) {
      return player.get();
    }
  }

  // id not found
  return nullptr;
}

PlayerData* Team::GetPlayerData(int playerID) {
  for (int i = 0; i < static_cast<int>(players.size()); i++) {
    if (players.at(i)->GetID() == playerID) {
      return teamData->GetPlayerData(i);
    }
  }

  assert(1 == 2);
  return nullptr;
}

FormationEntry Team::GetFormationEntry(int playerID) {
  for (int i = 0; i < static_cast<int>(players.size()); i++) {
    if (players.at(i)->GetID() == playerID) {
      return teamData->GetFormationEntry(i);
    }
  }

  assert(1 == 2);
  FormationEntry fail;
  return fail;
}

void Team::SetFormationEntry(int playerID, FormationEntry entry) {
  for (int i = 0; i < (signed int)players.size(); i++) {
    if (players.at(i)->GetID() == playerID) {
      teamData->SetFormationEntry(i, entry);
    }
  }
}

void Team::GetActivePlayers(std::vector<Player*>& activePlayers) {
  for (auto& player : players) {
    if (player->IsActive())
      activePlayers.push_back(player.get());
  }
}

void Team::AddHumanGamer(IHIDevice* hid, e_PlayerColor color) {
  auto humanGamer = std::make_unique<HumanGamer>(this, hid, color);

  humanGamer->SetSelectedPlayerID(
      AI_GetClosestPlayer(this, match->GetBall()->Predict(0).Get2D(), true)->GetID());

  humanGamers.push_back(std::move(humanGamer));

  switchPriority.push_back(humanGamers.size() - 1);
  designatedTeamPossessionPlayer =
      AI_GetClosestPlayer(this, match->GetBall()->Predict(0).Get2D(), false);
}

void Team::DeleteHumanGamers() {
  humanGamers.clear();
  switchPriority.clear();
}

std::vector<HumanGamer*> Team::GetHumanGamers() const {
  std::vector<HumanGamer*> result;
  result.reserve(humanGamers.size());
  for (const auto& humanGamer : humanGamers) {
    result.push_back(humanGamer.get());
  }
  return result;
}

e_PlayerColor Team::GetPlayerColor(int playerID) {
  for (unsigned int h = 0; h < humanGamers.size(); h++) {
    if (humanGamers.at(h)->GetSelectedPlayerID() == playerID)
      return humanGamers.at(h)->GetPlayerColor();
  }
  return e_PlayerColor_Default;
}

bool Team::IsHumanControlled(int playerID) {
  for (unsigned int h = 0; h < humanGamers.size(); h++) {
    if (humanGamers.at(h)->GetSelectedPlayerID() == playerID)
      return true;
  }
  return false;
}

bool Team::HasPossession() const {
  return hasPossession;
}

bool Team::HasUniquePossession() const {
  return HasPossession() && !match->GetTeam(abs(id - 1))->HasPossession();
}

int Team::GetTimeNeededToGetToBall_ms() const {
  return timeNeededToGetToBall_ms;
}

signed int Team::GetBestPossessionPlayerID() {
  return GetBestPossessionPlayer()->GetID();
}

Player* Team::GetBestPossessionPlayer() {
  int bestTime_ms = 10000000;
  Player* bestPlayer = nullptr;
  for (unsigned int i = 0; i < players.size(); i++) {
    if (players.at(i)->IsActive()) {
      int time_ms = players.at(i)->GetTimeNeededToGetToBall_ms();
      if (time_ms < bestTime_ms) {
        bestTime_ms = time_ms;
        bestPlayer = players.at(i).get();
      }
    }
  }

  assert(bestPlayer);

  return bestPlayer;
}

float Team::GetTeamPossessionAmount() const {
  return teamPossessionAmount;
}

float Team::GetFadingTeamPossessionAmount() const {
  return fadingTeamPossessionAmount;
}

void Team::SetFadingTeamPossessionAmount(float value) {
  fadingTeamPossessionAmount = clamp(value, 0.5, 1.5);
}

void Team::SetLastTouchPlayer(Player* player, e_TouchType touchType) {
  match->GetMatchData()->ObserveBallTouch(GetID(),player->GetID(),touchType!=e_TouchType_Accidental);
  lastTouchPlayers[touchType] = player;
  lastTouchPlayer = player;
  lastTouchType = touchType;
  player->SetLastTouchTime_ms(match->GetActualTime_ms());
  player->SetLastTouchType(lastTouchType);
  match->SetLastTouchTeamID(GetID(), touchType);
}

void Team::ResetSituation(const Vector3& focusPos) {
  CancelMobileReception();
  timeNeededToGetToBall_ms = 100;
  hasPossession = false;

  teamPossessionAmount = 1.0f;
  fadingTeamPossessionAmount = 1.0f;

  for (unsigned int i = 0; i < e_TouchType_SIZE; i++) {
    lastTouchPlayers[i] = 0;
  }
  lastTouchPlayer = 0;
  lastTouchType = e_TouchType_None;

  // 2027.57: the first man of the list may have been sent off (the goalkeeper).
  designatedTeamPossessionPlayer = players.at(0).get();
  for (auto& player : players)
    if (player->IsActive()) {
      designatedTeamPossessionPlayer = player.get();
      break;
    }

  for (unsigned int i = 0; i < players.size(); i++) {
    if (players.at(i)->IsActive()) {
      players.at(i)->ResetSituation(focusPos);
    }
  }

  GetController()->Reset();
}

void Team::HumanGamersSelectAnyone() {
  // make sure all human gamers have a player selected

  if (match->IsInPlay()) {
    for (unsigned int i = 0; i < humanGamers.size(); i++) {
      if (humanGamers.at(i)->GetSelectedPlayerID() == -1) {
        int playerID =
            AI_GetClosestPlayer(this, match->GetBall()->Predict(0).Get2D(), true)->GetID();
        humanGamers.at(i)->SetSelectedPlayerID(playerID);
      }
    }
  }
}

void Team::SelectPlayer(Player* player) {
  // printf("trying to switch to %s\n", player->GetPlayerData()->GetLastName().c_str());
  if (AllowsAutomaticPlayerSelection(ReadConfiguredPlayerSwitchMode(*GetConfiguration())) &&
      !IsHumanControlled(player->GetID()) && humanGamers.size() != 0) {  // already selected
    humanGamers.at(*switchPriority.begin())->SetSelectedPlayerID(player->GetID());
    switchPriority.push_back(*switchPriority.begin());
    switchPriority.pop_front();
    if (Verbose())
      printf("switched player to %s\n", player->GetPlayerData()->GetLastName().c_str());
  }
  designatedTeamPossessionPlayer = player;
}

void Team::DeselectPlayer(Player* player) {
  for (unsigned int i = 0; i < humanGamers.size(); i++) {
    int selectedPlayerID = humanGamers.at(i)->GetSelectedPlayerID();
    if (selectedPlayerID == player->GetID()) {
      Player* somePlayer = AI_GetClosestPlayer(this, player->GetPosition(), true, player);
      if (somePlayer) {
        humanGamers.at(i)->SetSelectedPlayerID(somePlayer->GetID());
      } else {
        humanGamers.at(i)->SetSelectedPlayerID(-1);
      }
    }
  }
}

void Team::ForgetPlayer(Player* gone) {
  for (Player*& toucher : lastTouchPlayers)
    if (toucher == gone)
      toucher = nullptr;
  if (lastTouchPlayer == gone) {
    lastTouchPlayer = nullptr;
    lastTouchType = e_TouchType_None;
  }
  if (mobileReceiver == gone->GetID() || mobilePasser == gone->GetID())
    CancelMobileReception();
  if (teamController)
    teamController->ForgetPlayer(gone);
  DeselectPlayer(gone);
  if (designatedTeamPossessionPlayer == gone)
    for (auto& player : players)
      if (player.get() != gone && player->IsActive()) {
        designatedTeamPossessionPlayer = GetBestPossessionPlayer();
        break;
      }
}

void Team::RelaxFatigue(float howMuch) {
  for (unsigned int i = 0; i < players.size(); i++) {
    if (players.at(i)->IsActive()) {
      players.at(i)->RelaxFatigue(howMuch);
    }
  }
}

void Team::Process() {
  if(!GetMobileIncomingPlayer())CancelMobileReception();
  if (!match->GetPause()) {
    const bool fullyManualSwitching = UsesFullyManualPlayerSwitching(*GetConfiguration());
    teamPossessionAmount =
        (float)(match->GetTeam(abs(GetID() - 1))->GetTimeNeededToGetToBall_ms() + 1500) /
        (float)(GetTimeNeededToGetToBall_ms() + 1500);
    float tmpFadingTeamPossessionAmount =
        fadingTeamPossessionAmount * 0.995f + clamp(teamPossessionAmount, 0.5f, 1.5f) * 0.005f;
    fadingTeamPossessionAmount += clamp(tmpFadingTeamPossessionAmount - fadingTeamPossessionAmount,
                                        -0.005f, 0.005f);  // maximum change per 10ms

    if (!match->IsInPlay() || match->IsInSetPiece() || match->GetBallRetainer() != 0) {
      if (match->GetBallRetainer() != 0) {
        fadingTeamPossessionAmount = teamPossessionAmount =
            (match->GetBallRetainer()->GetTeamID() == GetID()) ? 1.5f : 0.5f;
      } else {
        fadingTeamPossessionAmount = teamPossessionAmount =
            (match->GetBestPossessionTeamID() == GetID()) ? 1.5f : 0.5f;
      }
    }

    HumanGamersSelectAnyone();

    if (match->IsInPlay() && !match->IsInSetPiece()) {
      teamController->Process();

      if ((match->GetActualTime_ms() + 200 * id) % 400 == 0) {
        teamController->CalculateDynamicRoles();
        // printf("dynamic roles calc team %i\n", id);
      }

      if ((match->GetActualTime_ms() + 200 * id + 100) % 400 == 0) {
        teamController->CalculateManMarking();
        // printf("man marking calc team %i\n", id);
      }
    }

    for (unsigned int i = 0; i < players.size(); i++) {
      if (players.at(i)->IsActive()) {
        players.at(i)->Process();
      }
    }

    if (match->IsInPlay()) {
      for (unsigned int i = 0; i < humanGamers.size(); i++) {
        // switch button
        int selectedPlayerID = humanGamers.at(i)->GetSelectedPlayerID();
        Player* selectedPlayer = nullptr;
        selectedPlayer = GetPlayer(selectedPlayerID);
        assert(selectedPlayer);

        if (humanGamers.at(i)->GetHIDevice()->GetButton(e_ButtonFunction_Switch) &&
            !humanGamers.at(i)->GetHIDevice()->GetPreviousButtonState(e_ButtonFunction_Switch) &&
            (fullyManualSwitching ||
             ((!(selectedPlayerID == GetBestPossessionPlayerID() &&
                 selectedPlayerID == designatedTeamPossessionPlayer->GetID()) ||
               GetTeamPossessionAmount() < 1.0f) &&
              !selectedPlayer->HasUniquePossession()))) {
          int targetPlayerID = -1;
          Player* targetPlayer = nullptr;

          if (!IsHumanControlled(designatedTeamPossessionPlayer->GetID()) &&
              match->GetBestPossessionTeamID() == GetID()) {
            targetPlayer = designatedTeamPossessionPlayer;
          } else if (!IsHumanControlled(GetBestPossessionPlayer()->GetID()) &&
                     match->GetBestPossessionTeamID() == GetID()) {
            targetPlayer = GetBestPossessionPlayer();
          } else {
            targetPlayer = AI_GetBestSwitchTargetPlayer(
                match, this, humanGamers.at(i)->GetHIDevice()->GetDirection());
            if (targetPlayer)
              if (IsHumanControlled(targetPlayer->GetID()))
                targetPlayer = 0;
          }
          if (targetPlayer == GetGoalie())
            targetPlayer = 0;  // can not be goalie in current version, at least not during play,
                               // unless being directly passed to by teammate

          if (targetPlayer) {
            targetPlayerID = targetPlayer->GetID();
          }
          if (targetPlayerID != -1)
            humanGamers.at(i)->SetSelectedPlayerID(targetPlayerID);
        }
      }

    } else if (!fullyManualSwitching) {
      // make sure all human gamers don't have a player selected

      for (unsigned int i = 0; i < humanGamers.size(); i++) {
        if (humanGamers.at(i)->GetSelectedPlayerID() != -1) {
          humanGamers.at(i)->SetSelectedPlayerID(-1);
        }
      }
    }

    int designatedPlayerTime_ms = designatedTeamPossessionPlayer->GetTimeNeededToGetToBall_ms();
    Player* bestPlayer = GetBestPossessionPlayer();
    int oppTime_ms = match->GetTeam(abs(GetID() - 1))->GetTimeNeededToGetToBall_ms();
    if (designatedTeamPossessionPlayer != bestPlayer) {
      // switch only if other player is somewhat better, to overcome possession-chaos
      int bestPlayerTime_ms = bestPlayer->GetTimeNeededToGetToBall_ms();
      float timeRating = (float)(bestPlayerTime_ms + 500) / (float)(designatedPlayerTime_ms + 500);

      if (bestPlayer->HasPossession())
        timeRating *= 0.5f;
      if (designatedTeamPossessionPlayer->HasPossession())
        timeRating /= 0.5f;

      if (IsHumanControlled(bestPlayer->GetID()))
        timeRating *= 0.8f;
      if (IsHumanControlled(designatedTeamPossessionPlayer->GetID()))
        timeRating /= 0.8f;

      // current player can get to the ball before the closest opponent: less need to switch
      // if (GetID() == 0) printf("opptime: %i, designated time: %i\n", oppTime_ms,
      // designatedPlayerTime_ms);
      if (IsHumanControlled(bestPlayer->GetID()) == false &&
          designatedPlayerTime_ms < oppTime_ms - 100) {
        timeRating += 0.2f;
        timeRating *= 1.2f;
      }

      if (timeRating < 0.8f) {
        designatedTeamPossessionPlayer = bestPlayer;
      }
    }

    // printf("team id: %i, time: %i, other team id: %i, time: %i\n", GetID(),
    // GetTimeNeededToGetToBall_ms(), match->GetTeam(abs(GetID() - 1))->GetID(),
    // match->GetTeam(abs(GetID() - 1))->GetTimeNeededToGetToBall_ms());

    /*
      if (id == 0) {
        GetSmallDebugCircle1()->SetPosition(designatedTeamPossessionPlayer->GetPosition());
      } else {
        GetSmallDebugCircle2()->SetPosition(designatedTeamPossessionPlayer->GetPosition());
      }
    */
  }
}

void Team::NotifyMobilePass(Player* passer,Player* receiver){
  CancelMobileReception();
  if(!passer||!receiver||passer==receiver||receiver->GetTeamID()!=id)return;
  bool touchTeam=false;
  for(const auto& gamer:humanGamers)if(gamer->GetHIDevice()->GetDeviceType()==e_HIDeviceType_Touch)touchTeam=true;
  if(!touchTeam||!match->IsInPlay()||match->IsInSetPiece())return;
  mobileReceiver=receiver->GetID();mobilePasser=passer->GetID();mobilePassStamp=match->GetActualTime_ms();
}

Player* Team::GetMobileIncomingPlayer(){
  if(mobileReceiver<0||match->GetPause()||!match->IsInPlay()||match->IsInSetPiece()||
      match->GetActualTime_ms()>mobilePassStamp+6500||match->GetBallRetainer())return nullptr;
  Player* last=match->GetLastTouchPlayer();
  if(!last||last->GetTeamID()!=id||last->GetID()!=mobilePasser||last->GetLastTouchTime_ms()!=mobilePassStamp)return nullptr;
  for(const auto& candidate:players)if(candidate->GetID()==mobileReceiver&&candidate->IsActive()){
    const Vector3 toReceiver=(candidate->GetPosition()-match->GetBall()->Predict(0)).Get2D();
    if(toReceiver.GetLength()>1.f&&toReceiver.GetDotProduct(match->GetBall()->GetMovement().Get2D())<-.1f)return nullptr;
    return candidate.get();
  }
  return nullptr;
}

void Team::OrderMobileThrough(Player* passer,Player* runner,const Vector3& target){
  if(!passer||!runner||passer==runner)return;
  throughPasser=passer->GetID();throughRunner=runner->GetID();throughTarget=target.Get2D();
  throughKicked=0;throughUntil=match->GetActualTime_ms()+300;
}

void Team::KickedMobileThrough(Player* passer,Player* runner,const Vector3& target,float seconds){
  OrderMobileThrough(passer,runner,target);
  throughKicked=match->GetActualTime_ms();
  throughUntil=throughKicked+(unsigned long)(seconds*1000.f)+1500;
}

ufg::ThroughRun Team::MobileThroughRun(Player* player){
  ufg::ThroughRun run;
  if(throughRunner<0||player->GetID()!=throughRunner)return run;
  const unsigned long now=match->GetActualTime_ms();
  Player* last=match->GetLastTouchPlayer();
  const bool away=throughKicked>0;
  if(now>throughUntil||!match->IsInPlay()||match->IsInSetPiece()||match->GetBallRetainer()||
      (away&&(!last||last->GetID()!=throughPasser||last->GetTeamID()!=id||last->GetLastTouchTime_ms()!=throughKicked))){
    throughRunner=-1;return run;
  }
  const Vector3 position=player->GetPosition().Get2D(),velocity=player->GetMovement().Get2D();
  if(away)
    return ufg::RunOntoTheBall(position,velocity,player->GetMaxVelocity(),
        [this](int ms){return match->GetBall()->Predict(ms);},throughTarget);
  // Before the kick he stays level with the last man: he goes along the line, not over it.
  std::vector<Player*> opponents;match->GetTeam(1-id)->GetActivePlayers(opponents);
  const float line=std::max({ufg::LastLine(ufg::MobileRunners(opponents),GetSide()),
      match->GetBall()->Predict(0).coords[0]*float(-GetSide()),0.f});
  Vector3 way=throughTarget-position;
  if(way.GetLength()<1.f)return run;
  way.Normalize(Vector3(0));
  if((position+velocity*.25f).coords[0]*float(-GetSide())>line-.4f){
    if(std::fabs(way.coords[1])<.2f)return run;
    way=Vector3(0,way.coords[1]>0?1.f:-1.f,0);
    run.velocity=4.2f;
  }else run.velocity=player->GetMaxVelocity();
  run.active=true;run.direction=way;
  return run;
}

Vector3 Team::MobileReceptionVelocity(Player* receiver){
  if(receiver!=GetMobileIncomingPlayer())return Vector3(0);
  float nearest=100.f;
  for(const auto& opponent:match->GetTeam(1-id)->GetAllPlayers())if(opponent->IsActive())
    nearest=std::min(nearest,(opponent->GetPosition()-receiver->GetPosition()).Get2D().GetLength());
  return ufg::MobileMeetBallVelocity(receiver->GetPosition(),match->GetBall()->Predict(0),
      match->GetBall()->GetMovement(),receiver->GetMaxVelocity(),nearest);
}

void Team::PreparePutBuffers(unsigned long snapshotTime_ms) {
  for (unsigned int i = 0; i < players.size(); i++) {
    if (players.at(i)->IsActive()) {
      players.at(i)->PreparePutBuffers(snapshotTime_ms);
    }
  }
}

void Team::FetchPutBuffers(unsigned long putTime_ms) {
  for (unsigned int i = 0; i < players.size(); i++) {
    if (players.at(i)->IsActive()) {
      players.at(i)->FetchPutBuffers(putTime_ms);
    }
  }
}

void Team::Put() {
  for (unsigned int i = 0; i < players.size(); i++) {
    if (players.at(i)->IsActive()) {
      players.at(i)->Put();
    }
  }
}

void Team::Put2D() {
  for (unsigned int i = 0; i < players.size(); i++) {
    if (players.at(i)->IsActive()) {
      players.at(i)->Put2D();
    }
  }
}

void Team::Hide2D() {
  for (unsigned int i = 0; i < players.size(); i++) {
    if (players.at(i)->IsActive()) {
      players.at(i)->Hide2D();
    }
  }
}

void Team::UpdatePossessionStats() {
  for (unsigned int i = 0; i < players.size(); i++) {
    if (players.at(i)->IsActive()) {
      players.at(i)->UpdatePossessionStats();
    }
  }

  // possession?

  hasPossession = false;
  timeNeededToGetToBall_ms = 100000;
  for (int i = 0; i < (signed int)players.size(); i++) {
    if (players.at(i)->IsActive()) {
      if (players.at(i)->HasPossession())
        hasPossession = true;
      if (players.at(i)->GetTimeNeededToGetToBall_ms() < timeNeededToGetToBall_ms)
        timeNeededToGetToBall_ms = players.at(i)->GetTimeNeededToGetToBall_ms();
    }
  }
}

void Team::UpdateSwitch() {
#ifdef __ANDROID__
  if (match->IsInPlay() && !match->IsInSetPiece()) {
    Player* carrier = match->GetDesignatedPossessionPlayer();
    if (carrier && carrier->GetTeamID() != id) {
      for (auto& gamer : humanGamers) {
        IHIDevice* device = gamer->GetHIDevice();
        if (device->GetDeviceType() != e_HIDeviceType_Touch ||
            !device->GetButton(e_ButtonFunction_Pressure)) continue;
        Player* current = gamer->GetSelectedPlayer();
        // 2027.60: the man in the right place, not simply the nearest one (pressingsystem.hpp).
        Player* nearest = GetPlayer(teamController->GetPressPicture().next);
        const float currentDistance = current ? (current->GetPosition() - carrier->GetPosition()).GetLength() : 10000;
        const float bestDistance = nearest ? (nearest->GetPosition() - carrier->GetPosition()).GetLength() : 10000;
        const unsigned long lastSwitch=gamer->GetHumanController()->GetLastSwitchTime_ms();
        const unsigned long now=match->GetActualTime_ms();
        const bool firstPress=!device->GetPreviousButtonState(e_ButtonFunction_Pressure);
        // "Never switched" is stored as -10000 in an unsigned: a long time ago, not just now.
        const unsigned long sinceSwitch = now >= lastSwitch ? now - lastSwitch : 60000;
        if (nearest && nearest != current &&
            (ufg::MobileSwitchPresser(currentDistance, bestDistance, firstPress, sinceSwitch) ||
             ufg::FirstPressSwitch(currentDistance, bestDistance, firstPress, sinceSwitch)))
          gamer->SetSelectedPlayerID(nearest->GetID());
      }
    }
  }
#endif
  // lose turn on ball possession

  if (match->IsInPlay() && humanGamers.size() > 1) {
    int myTurn = *switchPriority.begin();
    if (humanGamers.at(myTurn)->GetSelectedPlayerID() ==
        match->GetDesignatedPossessionPlayer()->GetID()) {
      switchPriority.pop_front();
      switchPriority.push_back(myTurn);
    }
  }

  // autoswitch on proximity

  /* recently disabled
    if (match->IsInPlay() && humanGamers.size() > 0) {
      if (!IsHumanControlled(designatedTeamPossessionPlayer->GetID()) &&
          designatedTeamPossessionPlayer->GetTimeNeededToGetToBall_ms() < 2000 && // proximity
          designatedTeamPossessionPlayer->GetTimeNeededToGetToBall_ms() <=
    this->GetTimeNeededToGetToBall_ms() && // sometimes, the designated team possession player is
    not the player quickest to ball. don't autoswitch then GetTeamPossessionAmount() > 1.3f)
    SelectPlayer(designatedTeamPossessionPlayer);
    }
  */

  // if (GetID() == 0) printf("teamposs %f\n", GetTeamPossessionAmount());

  // team player in possession is not human selected

  if (match->IsInPlay() && humanGamers.size() > 0) {
    if (!IsHumanControlled(designatedTeamPossessionPlayer->GetID()) &&
        (designatedTeamPossessionPlayer->HasUniquePossession() || match->IsInSetPiece())) {
      if (designatedTeamPossessionPlayer != GetGoalie()) {
        SelectPlayer(designatedTeamPossessionPlayer);
      }
    }
  }

  // 2027.26: the human controls his keeper while the keeper holds the ball - walks with it,
  // chooses the receiver and throws (keeperthrow.hpp); before, the CPU lofted it upfield at once.
  // Control goes back to an outfield player when the ball has left the hands, or to the CPU
  // keeper after kKeeperHumanHold_ms so the ball is never held forever.
  if (humanGamers.size() > 0 && !ufg::KeeperHandOverDisabled()) {
    Player* keeper = GetGoalie();
    const bool holds = keeper && match->GetBallRetainer() == keeper;
    if (keeper && ufg::HumanControlsHoldingKeeper(holds, match->IsInPlay(), match->IsInSetPiece(),
                                                  keeper->GetPossessionDuration_ms())) {
      if (!IsHumanControlled(keeper->GetID())) {
        SelectPlayer(keeper);
        keeperHandedToHuman = IsHumanControlled(keeper->GetID());
      }
    } else if (keeperHandedToHuman) {
      keeperHandedToHuman = false;
      if (keeper && IsHumanControlled(keeper->GetID())) DeselectPlayer(keeper);
    }
  }
}

Player* Team::GetGoalie() {
  for (unsigned int i = 0; i < players.size(); i++) {
    if (players.at(i)->IsActive()) {
      if (players.at(i)->GetFormationEntry().role == e_PlayerRole_GK)
        return players.at(i).get();
    }
  }

  return nullptr;
}

void Team::SetKitNumber(int num) {
  // new kits on the block!
  boost::intrusive_ptr<Resource<Surface>> newKit = FetchClubKit(GetTeamData(), num, GetID());

  for (unsigned int i = 0; i < players.size(); i++) {
    if (players.at(i)->IsActive()) {
      if (players.at(i)->GetFormationEntry().role != e_PlayerRole_GK)
        players.at(i)->SetKit(newKit);
    }
  }

  kit = newKit;
}
