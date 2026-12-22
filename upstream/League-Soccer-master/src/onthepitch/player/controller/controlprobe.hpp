// UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-22.
// 2027.54, PC preview only (UFG_CONTROL_PROBE=1): how long the player on the ball needs to answer.
// stick: from a turn of the stick by more than 50 degrees to his run pointing within 30 degrees
// of it (react: to the first clip chosen after the turn); pass: from the press of Pass to the kick touching the ball. Match time, so the speed of
// the PC does not matter. A summary is logged every 5 samples.
#pragma once
#if defined(__ANDROID__) && !defined(__aarch64__)
#include <SDL2/SDL_log.h>
#include <algorithm>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>
#include "../../player/player.hpp"
#include "../../match.hpp"
#include "../../team.hpp"
#include "../../../hid/ihidevice.hpp"
namespace ufg {
class ControlProbe {
public:
  void Tick(Match* match, Player* player, IHIDevice* hid) {
    static const bool on = std::getenv("UFG_CONTROL_PROBE") != nullptr;
    if (!on)
      return;
    const unsigned long now = match->GetActualTime_ms();
    // The kick hands the control to the receiver in the same tick.
    if (player != who && who && passSince && now - last < 60 &&
        who->GetCurrentFunctionType() == e_FunctionType_ShortPass) {
      Add(passes[passState], long(now - passSince));
      passSince = 0;
    }
    if (player != who || !match->IsInPlay() || match->IsInSetPiece() || now < last || now - last > 60) {
      who = player;
      stickSince = passSince = reactSince = 0;
      held = hid->GetDirection();
    }
    last = now;
    // Lost the ball: it comes back to his feet after a second, so the run has enough samples.
    if (match->GetLastTouchTeamID() == player->GetTeamID() || !match->IsInPlay() ||
        match->IsInSetPiece())
      ours = now;
    if (now - ours > 1000) {
      match->GetBall()->SetPosition(player->GetPosition() + player->GetDirectionVec() * .7f +
                                    Vector3(0, 0, .11f));
      match->GetBall()->SetMomentum(player->GetMovement() * 1.1f);
      player->GetTeam()->SetLastTouchPlayer(player, e_TouchType_Intentional_Nonkicked);
      ours = now;
    }
    const bool mine = player->HasPossession() && match->GetDesignatedPossessionPlayer() == player;
    const Vector3 stick = hid->GetDirection();
    if (stick.GetLength() > .5f && std::fabs(stick.GetAngle2D(held)) > .87f) {
      held = stick;
      stickSince = mine && !passSince ? now : 0;
      stickState = State(player);
      reactSince = stickSince;
    }
    // A clip that starts after the turn of the stick was chosen for the new direction.
    const int frame = player->GetCurrentFrame();
    if (reactSince && frame < lastFrame) {
      reacts[stickState].push_back(long(now - reactSince));
      reactSince = 0;
    }
    lastFrame = frame;
    if (stickSince) {
      if (!mine && now - player->GetLastTouchTime_ms() > 700)
        stickSince = 0;
      else if (player->GetMovement().GetLength() > .8f &&
               std::fabs(player->GetMovement().Get2D().GetAngle2D(held)) < .52f) {
        Add(turns[stickState], long(now - stickSince));
        stickSince = 0;
      } else if (now - stickSince > 1500) {
        Add(turns[stickState], 1500);
        stickSince = 0;
      }
    }
    // How the receiver of a pass moves until the ball is his.
    Player* incoming = player->GetTeam()->GetMobileIncomingPlayer();
    if (incoming && now - player->GetTeam()->GetMobilePassStamp() > 300 &&
        (match->GetBall()->Predict(0) - incoming->GetPosition()).Get2D().GetLength() > 1.5f) {
      if (incoming->GetMovement().GetLength() < 1.f) {
        waited++;
        // why: whose ball the engine thinks it is, his clip, the ball
        const Vector3 ball = match->GetBall()->Predict(0),
                      move = match->GetBall()->GetMovement().Get2D(),
                      to = (incoming->GetPosition() - ball).Get2D();
        const float aim = move.GetNormalized(Vector3(1, 0, 0)).GetDotProduct(to.GetNormalized(Vector3(1, 0, 0)));
        why[std::string(match->GetDesignatedPossessionPlayer() == incoming ? "his" : "other") +
            " clip" + std::to_string(int(incoming->GetCurrentFunctionType())) +
            (ball.coords[2] > 1.2f ? " high" : "") + (move.GetLength() < 1.f ? " dead" : "") +
            (aim < .5f ? " past" : " at him") +
            (stick.GetLength() > .15f && stick.GetNormalized(move).GetDotProduct(-to.GetNormalized(move)) < .35f
                 ? " thumb-away" : "") + (to.GetLength() < 4.f ? " near" : "")]++;
      }
      speeds += incoming->GetMovement().GetLength();
      ticks++;
    }
    if (hid->GetButton(e_ButtonFunction_ShortPass) &&
        !hid->GetPreviousButtonState(e_ButtonFunction_ShortPass) && mine) {
      passSince = now;
      passTouch = player->GetLastTouchTime_ms();
      passState = State(player);
      stickSince = 0;
    }
    if (passSince) {
      const auto type = player->GetCurrentFunctionType();
      if (type == e_FunctionType_ShortPass && player->GetLastTouchTime_ms() > passTouch &&
          !player->TouchPending()) {
        Add(passes[passState], long(now - passSince));
        passSince = 0;
      } else if (now - passSince > 2000) {
        lost++;
        passSince = 0;
      } else if (type != e_FunctionType_ShortPass) {
        passTouch = player->GetLastTouchTime_ms();
      }
    }
  }

private:
  // 0 running or dribbling, 1 in a touch clip before the contact, 2 after the contact
  static int State(Player* p) {
    const auto type = p->GetCurrentFunctionType();
    if (type != e_FunctionType_Trap && type != e_FunctionType_BallControl &&
        type != e_FunctionType_Interfere)
      return 0;
    return p->TouchPending() ? 1 : 2;
  }
  void Add(std::vector<long>& list, long ms) {
    list.push_back(ms);
    if (++samples % 5 == 0)
      Report();
  }
  void Report() {
    static const char* names[3] = {"running", "before touch", "after touch"};
    const auto line = [](const char* what, const char* state, std::vector<long> v) {
      if (v.empty())
        return;
      std::sort(v.begin(), v.end());
      SDL_Log("[control] %s %s: n=%d median=%ld p80=%ld max=%ld ms", what, state, int(v.size()),
              v[v.size() / 2], v[v.size() * 4 / 5], v.back());
    };
    for (int i = 0; i < 3; i++)
      line("stick", names[i], turns[i]);
    for (int i = 0; i < 3; i++)
      line("pass", names[i], passes[i]);
    std::vector<long> all;
    for (const auto& v : passes)
      all.insert(all.end(), v.begin(), v.end());
    line("pass", "ALL", all);
    for (int i = 0; i < 3; i++)
      line("react", names[i], reacts[i]);
    all.clear();
    for (const auto& v : reacts)
      all.insert(all.end(), v.begin(), v.end());
    line("react", "ALL", all);
    all.clear();
    for (const auto& v : turns)
      all.insert(all.end(), v.begin(), v.end());
    line("stick", "ALL", all);
    if (ticks)
      SDL_Log("[control] receiver: n=%d standing %.0f%% of the time, %.1f m/s on average", ticks,
              100. * waited / ticks, speeds / ticks);
    for (const auto& w : why)
      if (w.second * 20 > waited)
        SDL_Log("[control] standing because %s: %.0f%%", w.first.c_str(), 100. * w.second / waited);
    SDL_Log("[control] match time %.1f s", last * .001);
    SDL_Log("[control] passes not played within 2 s: %d", lost);
  }
  Player* who = nullptr;
  Vector3 held = Vector3(0);
  unsigned long ours = 0, last = 0, stickSince = 0, passSince = 0, passTouch = 0, reactSince = 0;
  int lastFrame = 0, stickState = 0, passState = 0, samples = 0, lost = 0;
  int waited = 0, ticks = 0;
  double speeds = 0;
  std::map<std::string, int> why;
  std::vector<long> turns[3], passes[3], reacts[3];
};
}  // namespace ufg
#endif
