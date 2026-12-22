// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.


#include "radar.hpp"
#ifdef __ANDROID__
#include "mobile_room.hpp"
#endif

#include <cmath>

#include <SDL2/SDL.h>
#include <SDL2/SDL2_rotozoom.h>

#include "../../gamedefines.hpp"
#include "../../onthepitch/match.hpp"
#include "../../onthepitch/mobileoffside.hpp"
#include "utils/gui2/windowmanager.hpp"

namespace blunted {
namespace {

constexpr float kRadarAspectRatio = 550.0f / 360.0f;
constexpr float kBallHeightPercent = 1.2f;
constexpr float kAvatarHeightPercent = 1.6f;

}  // namespace

Gui2Radar::Gui2Radar(Gui2WindowManager* windowManager, const std::string& name, float x_percent,
                     float y_percent, float width_percent, float height_percent, Match* match,
                     const Vector3& color1_1, const Vector3& color1_2, const Vector3& color2_1,
                     const Vector3& color2_2)
    : Gui2View(windowManager, name, x_percent, y_percent, width_percent, height_percent),
      match(match),
      color1_1(color1_1),
      color1_2(color1_2),
      color2_1(color2_1),
      color2_2(color2_2) {
  // todo: use colors!

  radarWidthPercent = windowManager->GetWidthPercentForHeight(height_percent, kRadarAspectRatio);
  radarXOffsetPercent = (width_percent - radarWidthPercent) * 0.5f;
  ballWidthPercent = windowManager->GetWidthPercentForHeight(kBallHeightPercent, 1.0f);
  avatarWidthPercent = windowManager->GetWidthPercentForHeight(kAvatarHeightPercent, 1.0f);

  bg = new Gui2Image(windowManager, "bg_radar", radarXOffsetPercent, 0, radarWidthPercent,
                     height_percent);
  this->AddView(bg);
  bg->LoadImage("media/menu/radar/radar.png");
  bg->Show();

  ball = new Gui2Image(windowManager, "radar_ball", 0, 0, ballWidthPercent, kBallHeightPercent);
  this->AddView(ball);
  ball->LoadImage("media/menu/radar/ball.png");
  ball->Show();

  offsideLine = new Gui2Frame(windowManager, "radar_offside_line", 0, 0, 0.35f, height_percent, true);
  offsideLine->SetZPriority(2);
  this->AddView(offsideLine);
  offsideLine->Hide();

  offsideMarker = new Gui2Frame(windowManager, "radar_offside_marker", 0, 0, avatarWidthPercent * 1.35f, kAvatarHeightPercent * 1.35f, true);
  offsideMarker->SetZPriority(3);
  this->AddView(offsideMarker);
  offsideMarker->Hide();

  this->Show();
}

Gui2Radar::~Gui2Radar() {}

void Gui2Radar::ReloadAvatars(int teamID, unsigned int playerCount) {
  auto& avatars = (teamID == 0) ? team1avatars : team2avatars;
  std::string imgPath = (teamID == 0) ? "media/menu/radar/p1.png" : "media/menu/radar/p2.png";

  for (auto* avatar : avatars) {
    avatar->Exit();
    delete avatar;
  }
  avatars.clear();

  for (unsigned int i = 0; i < playerCount; i++) {
    Gui2Image* avatar =
        new Gui2Image(windowManager, "radar_avatar_" + int_to_str(teamID) + "_" + int_to_str(i), 0,
                      0, avatarWidthPercent, kAvatarHeightPercent);
    avatar->SetZPriority(0);
    this->AddView(avatar);
    avatar->LoadImage(imgPath);
    avatar->Show();
    avatars.push_back(avatar);
  }
}

void Gui2Radar::Process() {}

void Gui2Radar::Put() {
  auto getRadarPos = [this](const Vector3& position, float elementWidth,
                            float elementHeight) -> Vector3 {
    Vector3 pos2d = position * Vector3(1 / (pitchHalfW * 2), -(1 / (pitchHalfH * 2)), 0);
    pos2d = pos2d + Vector3(0.5, 0.5, 0);
    pos2d = pos2d * Vector3(0.96f, 0.96f, 0) + Vector3(0.02f, 0.02f, 0);  // margin
    return Vector3(radarXOffsetPercent + pos2d.coords[0] * radarWidthPercent - elementWidth * 0.5f,
                   pos2d.coords[1] * height_percent - elementHeight * 0.5f, 0);
  };

  bool replica=false;
#ifdef __ANDROID__
  replica=ufg::room::Guest()&&ufg::room::Active();
#endif
  Vector3 ballPos =
      getRadarPos((replica?match->GetBall()->GetBallGeom()->GetPosition():match->GetBall()->Predict(0)).Get2D(), ballWidthPercent, kBallHeightPercent);
  ball->SetPosition(ballPos.coords[0], ballPos.coords[1]);
  ball->SetZPriority(1);  // ball on top

  // get player positions
  for (int t = 0; t < 2; t++) {
    std::vector<Player*> teamPlayers;
    match->GetActiveTeamPlayers(t, teamPlayers);
    auto& avatars = (t == 0) ? team1avatars : team2avatars;

    if (teamPlayers.size() != avatars.size()) {
      ReloadAvatars(t, teamPlayers.size());
    }

    for (unsigned int i = 0; i < teamPlayers.size(); i++) {
#ifdef __ANDROID__
      if(replica&&!ufg::room::ReplicaActive(t,i)){avatars.at(i)->Hide();continue;}else avatars.at(i)->Show();
#endif
      Vector3 pos =
          getRadarPos(replica?teamPlayers.at(i)->GetGeomPosition():teamPlayers.at(i)->GetPosition(), avatarWidthPercent, kAvatarHeightPercent);
      avatars.at(i)->SetPosition(pos.coords[0], pos.coords[1]);
    }
  }

  // VAR-style offside radar line overlay (shown for 5 s after each offside call)
  const auto offsideCall = ufg::offside::Current();
  if (ufg::offside::Active(offsideCall, match->GetActualTime_ms())) {
    const Vector3 linePos =
        getRadarPos(Vector3(offsideCall.lineX, 0.f, 0.f), 0.35f, height_percent);
    offsideLine->SetPosition(linePos.coords[0], 0.f);
    offsideLine->Show();
    const Vector3 markPos = getRadarPos(
        Vector3(offsideCall.attackerX, offsideCall.attackerY, 0.f),
        avatarWidthPercent * 1.35f, kAvatarHeightPercent * 1.35f);
    offsideMarker->SetPosition(markPos.coords[0], markPos.coords[1]);
    offsideMarker->Show();
  } else {
    offsideLine->Hide();
    offsideMarker->Hide();
  }
}

}  // namespace blunted
