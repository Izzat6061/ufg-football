// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "matchdata.hpp"

MatchData::MatchData(int team1DatabaseID, int team2DatabaseID) {
  teamData[0] = std::make_unique<TeamData>(team1DatabaseID);
  teamData[1] = std::make_unique<TeamData>(team2DatabaseID);

  goalCount[0] = 0;
  goalCount[1] = 0;

  possessionTime_ms[0] = 0;
  possessionTime_ms[1] = 0;

  possession60seconds = 0.0f;
  historySaved = false;
}

void MatchData::AddPossessionTime_10ms(int teamID) {
  possessionTime_ms[teamID] += 10;
  if (teamID == 0)
    possession60seconds = std::max(possession60seconds - 0.01f, -60.0f);
  else if (teamID == 1)
    possession60seconds = std::min(possession60seconds + 0.01f, 60.0f);
  // printf("pos60s: %f\n", possession60seconds);
}
