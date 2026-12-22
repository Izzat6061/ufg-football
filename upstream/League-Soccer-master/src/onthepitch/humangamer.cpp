#include "humangamer.hpp"

#include "../main.hpp"
#include "managers/resourcemanagerpool.hpp"
#include "managers/usereventmanager.hpp"
#include "scene/objectfactory.hpp"
#include "team.hpp"

HumanGamer::HumanGamer(Team* team, IHIDevice* hid, e_PlayerColor color)
    : team(team), hid(hid), playerColor(color) {
  controller = new HumanController(team->GetMatch(), hid);

  std::vector<Player*> activePlayers;
  team->GetActivePlayers(activePlayers);
  selectedPlayer = 0;
  SetSelectedPlayerID(-1);
}

HumanGamer::~HumanGamer() {
  if (Verbose())
    printf("exiting humangamer.. ");
  delete controller;
  // todo: team is being destructed at this point, cannot use its methods
  // Player *currentPlayer = team->GetPlayer(selectedPlayerID);
  if (selectedPlayer) {
    selectedPlayer->SetExternalController(0);
    selectedPlayer->SetDebug(false);
  }
  if (Verbose())
    printf("done\n");
}

int HumanGamer::GetSelectedPlayerID() const {
  if (selectedPlayer)
    return selectedPlayer->GetID();
  else
    return -1;
}

void HumanGamer::SetSelectedPlayerID(int id) {
  // Footballer career: never switch away from the career player while he is on the pitch.
  if (const int locked = team->GetLockedPlayerID(); locked >= 0) {
    Player* own = team->GetPlayer(locked);
    if (own && own->IsActive())
      id = locked;
  }
  // 2027.57: only somebody who is on the pitch can be controlled.
  Player* next = id != -1 ? team->GetPlayer(id) : nullptr;
  if (next && !next->IsActive())
    next = nullptr;
  if (id != -1 && !next && selectedPlayer && selectedPlayer->IsActive())
    return;
  if (selectedPlayer) {
    if (selectedPlayer == next)
      return;
    selectedPlayer->SetExternalController(0);
    selectedPlayer->SetDebug(false);
  }
  if (next) {
    selectedPlayer = next;
    selectedPlayer->SetExternalController(controller);
    if (team->GetID() == 0) {
      selectedPlayer->SetDebug(true);
    }
  } else {
    selectedPlayer = 0;
  }
}

void HumanGamer::PreparePutBuffers() {}

void HumanGamer::Put() {}
