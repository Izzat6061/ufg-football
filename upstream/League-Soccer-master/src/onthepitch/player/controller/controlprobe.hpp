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
#include "../../../hid/touchgamepad.hpp"
#include "menu/menutask.hpp"
#include <cstring>
#include <random>
#include "../../mobileactionflags.hpp"
namespace ufg {
// 2027.55 UFG_SHOT_DRILL=1: again and again the ball is put at the feet of the player under the thumb,
// 12 to 26 m from the goal, and he shoots with a random stick and hold of the button.
class ShotDrill {
public:
  void Tick(Match* match, Player* player) {
    static const char* on = std::getenv("UFG_SHOT_DRILL");
    if (!on)
      return;
    auto* touch = blunted::TouchGamepad::GetInstance();
    if (!touch || !match->IsInPlay() || match->IsInSetPiece())
      return;
    const unsigned long now = match->GetActualTime_ms();
    const float side = float(-player->GetTeam()->GetSide());  // where he attacks
    const auto u = [this](float a, float b) {
      return std::uniform_real_distribution<float>(a, b)(rng);
    };
    // The ball is judged a hand's breadth before the line and put back at once: no goal, no
    // celebration, so there are some thirty shots a minute.
    const Vector3 ball = match->GetBall()->Predict(0), flight = match->GetBall()->GetMovement();
    const float left = pitchHalfW - .45f - ball.coords[0] * side;
    const char* result = nullptr;
    if (count && left < 0.f && flight.coords[0] * side > 2.f) {
      const float t = .45f / (flight.coords[0] * side);
      const float at = std::fabs(ball.coords[1] + flight.coords[1] * t), z = ball.coords[2];
      const bool in = at < 3.60f && z < 2.38f;
      result = !in ? (at < 3.8f && z < 2.6f ? "post" : "wide")
               : match->GetLastTouchTeamID() == player->GetTeamID() ? "GOAL" : "GOAL-touched";
    } else if (count && match->GetBallRetainer()) {
      result = "caught";
    } else if (now > next) {
      result = match->GetLastTouchTeamID() == player->GetTeamID() ? "none" : "parried";
    }
    if (result || !count) {
      if (count)
        std::printf("[drill] %d dist=%.1f y=%.1f charge=%.2f stick=%.2f speed=%.1f wait=%lu -> %s\n", count,
                    distance, y, charge, aim, fastest, struck ? struck - start - 350 : 0, result);
      std::fflush(stdout);
      fastest = 0.f;
      struck = 0;
      count++;
      distance = std::strchr(on, 'c') ? u(16.f, 36.f) : u(12.f, 26.f);
      y = u(-11.f, 11.f);
      charge = std::atof(on) > 1.5 ? .75f : u(0.f, 1.f);
      aim = u(-1.f, 1.f);
      const Vector3 at((pitchHalfW - distance) * side, y, 0), goal(pitchHalfW * side, 0, 0);
      match->SetBallRetainer(nullptr);
      player->ResetPosition(at, goal);
      for (const auto& other : match->GetTeam(1 - player->GetTeamID())->GetAllPlayers())
        if (other->IsActive() && other->GetFormationEntry().role == e_PlayerRole_GK)
          other->ResetPosition(goal + (at - goal).GetNormalized(Vector3(-side, 0, 0)) * 1.9f, at);
        else if (other->IsActive() && (other->GetPosition() - at).GetLength() < 4.f)
          other->ResetPosition(at - Vector3(side * 7.f, 0, 0), goal);
      match->GetBall()->SetPosition(at + Vector3(side * .8f, 0, .11f));
      match->GetBall()->SetMomentum(Vector3(side * 3.5f, 0, 0));
      player->GetTeam()->SetLastTouchPlayer(player, e_TouchType_Intentional_Nonkicked);
      start = now;
      next = now + 3000;
    }
    if (now - start > 350)
      fastest = std::max(fastest, flight.GetLength());
    if (now - start > 350 && !struck && flight.GetLength() > 14.f)
      struck = now;
    const bool shoot = now - start > 350 && now - start < 450;
    // The stick is in screen axes for the left-to-right team; y is mirrored by TouchGamepad.
    touch->SubmitSnapshot(side, now - start < 900 ? -aim * side : 0.f, shoot ? (std::strchr(on, 'c') ? 2u | ufg::MobilePowerShotFlag : std::strchr(on, 'f') ? 2u | 128u | (std::strchr(on, 'l') ? ufg::MobileBendLeftFlag : std::strchr(on, 'r') ? ufg::MobileBendRightFlag : 0u) : 2u) : 0u, true, charge);
  }

private:
  std::mt19937 rng{7};
  unsigned long next = 0, start = 0, struck = 0;
  int count = 0;
  float distance = 0, y = 0, charge = 0, aim = 0, fastest = 0;
};
// 2027.55 UFG_PASS_DRILL=1: passes as a person plays them: he runs with the ball for a moment, sees
// a free man, points at him (up to 12 degrees off) and taps Pass.
class PassDrill {
public:
  Player* meant = nullptr;
  void Tick(Match* match, Player* player) {
    static const char* on = std::getenv("UFG_PASS_DRILL");
    if (!on)
      return;
    auto* touch = blunted::TouchGamepad::GetInstance();
    if (!touch)
      return;
    const unsigned long now = match->GetActualTime_ms();
    if (!match->IsInPlay() || match->IsInSetPiece()) {  // kick-off, throw-in, corner: just play it
      touch->SubmitSnapshot(0, 0, now % 1500 < 90 ? 1u : 0u, true, .25f);
      return;
    }
    const auto u = [this](float a, float b) {
      return std::uniform_real_distribution<float>(a, b)(rng);
    };
    const float side = float(-player->GetTeam()->GetSide());
    const bool mine = player->HasPossession() && match->GetDesignatedPossessionPlayer() == player;
    if (player != who || now < last || now - last > 60) {
      who = player;
      decide = now + (unsigned long)(u(350.f, 1300.f));
      pressAt = 0;
      stick = Vector3(side, u(-.7f, .7f), 0).GetNormalized(Vector3(side, 0, 0));
    }
    last = now;
    // 2027.60 "early": the pass to come is asked for .15 to 1.1 s before the ball is his.
    static const bool early = on[0] == 'e';
    bool ask = mine && now > decide;
    if (early) {
      const Vector3 ball = match->GetBall()->Predict(0);
      const float away = (ball - player->GetPosition()).Get2D().GetLength(),
                  pace = match->GetBall()->GetMovement().Get2D().GetLength();
      const bool his = player->GetTeam()->GetMobileIncomingPlayer() == player &&
                       match->GetLastTouchPlayer() != player && pace > 4.f;
      const unsigned long stamp = player->GetTeam()->GetMobilePassStamp();
      if (asked && !touched && match->GetLastTouchPlayer() == asked)
        touched = now;
      if (asked && (stamp != askStamp || now - askedAt > 2600 || match->GetLastTouchTeamID() != asked->GetTeamID())) {
        const bool played = stamp != askStamp;
        std::printf("[early] lead %.0f ms, %.1f m -> %s, %ld ms after the button, %ld ms after his first touch\n", lead, from,
                    played ? "played" : now - askedAt > 2600 ? "LOST" : "intercepted", long(now - askedAt), touched ? long(now - touched) : -1);
        asked = nullptr;
      }
      if (his && !lead0) lead0 = u(150.f, 1100.f);
      if (!his) lead0 = 0;
      if (his && !asked && !pressAt && away / pace * 1000.f < lead0) {
        ask = true;
        lead = away / pace * 1000.f;
        from = away;
      }
    }
    if (ask && !pressAt) {
      std::vector<Player*> mates, theirs;
      player->GetTeam()->GetActivePlayers(mates);
      match->GetTeam(1 - player->GetTeamID())->GetActivePlayers(theirs);
      std::vector<Player*> open;
      // 2027.62 "far": the man he means stands 24 to 50 m away and a nearer mate stands in about the
      // same direction. The long pass (held button) and the high one (flick up) by turns.
      static const bool far = on[0] == 'f';
      if (far) {
        const Vector3 me = player->GetPosition();
        for (Player* p : mates) {
          const Vector3 to = (p->GetPosition() - me).Get2D();
          if (p == player || p->GetFormationEntry().role == e_PlayerRole_GK || to.GetLength() < 24.f || to.GetLength() > 50.f)
            continue;
          bool nearer = false;
          for (Player* q : mates) {
            const Vector3 at = (q->GetPosition() - me).Get2D();
            nearer |= q != p && q != player && at.GetLength() > 5.f && at.GetLength() < 20.f &&
                      std::fabs(at.GetAngle2D(to)) < .40f;
          }
          if (nearer)
            open.push_back(p);
        }
        high = !high;
      } else for (Player* p : mates) {
        const float d = (p->GetPosition() - player->GetPosition()).Get2D().GetLength();
        if (p != player && p->GetFormationEntry().role != e_PlayerRole_GK && d > 5.f && d < 32.f &&
            MobileInterceptRisk(player->GetPosition(), p->GetPosition() + p->GetMovement() * .35f, theirs) < .45f)
          open.push_back(p);
      }
      if (!open.empty()) {
        meant = open[std::min(size_t(u(0.f, float(open.size()))), open.size() - 1)];
        stick = (meant->GetPosition() - player->GetPosition()).Get2D().GetNormalized(stick)
                    .GetRotated2D(far ? u(-.14f, .14f) : u(-.21f, .21f));
        charge = !far ? .25f : high ? u(.62f, 1.f) : u(.85f, 1.f);
        pressAt = now + (early && !mine ? 0 : 110);
        if (early && !mine) {
          asked = player;
          askedAt = now;
          askStamp = player->GetTeam()->GetMobilePassStamp();
          touched = 0;
        }
      }
    }
    const bool press = pressAt && now >= pressAt && now < pressAt + 90;
    if (pressAt && now > pressAt + 1200) {
      pressAt = 0;
      decide = now + 300;
    }
    static const bool longer = on[0] == 'f';
    touch->SubmitSnapshot(stick.coords[0], -stick.coords[1], !press ? 0u : longer && high ? 8u | 16384u : 1u, true, charge);
  }
  bool high = false;

private:
  std::mt19937 rng{std::getenv("UFG_SEED") ? unsigned(std::atoi(std::getenv("UFG_SEED"))) : 11u};
  float charge = .25f;
  Player* who = nullptr;
  Vector3 stick = Vector3(1, 0, 0);
  unsigned long last = 0, decide = 0, pressAt = 0;
  Player* asked = nullptr;
  unsigned long askedAt = 0, askStamp = 0, touched = 0;
  float lead0 = 0, lead = 0, from = 0;
};
// 2027.60 UFG_THROUGH_DRILL=1: the same for the through ball: he runs at the goal, sees a mate who
// is level with him or further up, points at him or into the space in front of him and presses
// Through ("tap" to 0.6 of the gauge).
class ThroughDrill {
public:
  void Tick(Match* match, Player* player) {
    static const char* on = std::getenv("UFG_THROUGH_DRILL");
    if (!on)
      return;
    auto* touch = blunted::TouchGamepad::GetInstance();
    if (!touch)
      return;
    const unsigned long now = match->GetActualTime_ms();
    if (!match->IsInPlay() || match->IsInSetPiece()) {
      touch->SubmitSnapshot(0, 0, now % 1500 < 90 ? 1u : 0u, true, .25f);
      return;
    }
    const auto u = [this](float a, float b) {
      return std::uniform_real_distribution<float>(a, b)(rng);
    };
    const float side = float(-player->GetTeam()->GetSide());
    const bool mine = player->HasPossession() && match->GetDesignatedPossessionPlayer() == player;
    ticks++;
    had += mine;
    if (ticks % 1500 == 0)
      std::printf("[thr] %.0f s, ball %.0f s, looked %d, nobody ahead %d, pressed %d\n", ticks * .01,
                  had * .01, looked, empty, pressed);
    if (player != who || now < last || now - last > 60) {
      who = player;
      decide = now + (unsigned long)(u(500.f, 1500.f));
      pressAt = 0;
      stick = Vector3(side, u(-.6f, .6f), 0).GetNormalized(Vector3(side, 0, 0));
    }
    last = now;
    if (mine && !pressAt && now > decide && match->GetLastTouchPlayer() == player &&
        now - player->GetTeam()->GetMobilePassStamp() > 4500) {
      std::vector<Player*> mates, open;
      player->GetTeam()->GetActivePlayers(mates);
      for (Player* p : mates) {
        const Vector3 to = (p->GetPosition() - player->GetPosition()).Get2D();
        if (p != player && p->GetFormationEntry().role != e_PlayerRole_GK && to.GetLength() > 6.f &&
            to.GetLength() < 34.f && to.coords[0] * side > .25f * to.GetLength())
          open.push_back(p);
      }
      looked++;
      if (open.empty()) {
        // He has run past everybody: back to midfield with the ball, the others stay up there.
        empty++;
        decide = now + 700;
        const Vector3 at(side * u(-14.f, 8.f), u(-20.f, 20.f), 0);
        player->ResetPosition(at, Vector3(side * pitchHalfW, 0, 0));
        match->GetBall()->SetPosition(at + Vector3(side * .7f, 0, .11f));
        match->GetBall()->SetMomentum(Vector3(side * 3.f, 0, 0));
        player->GetTeam()->SetLastTouchPlayer(player, e_TouchType_Intentional_Nonkicked);
      } else {
        pressed++;
        Player* mate = open[std::min(size_t(u(0.f, float(open.size()))), open.size() - 1)];
        stick = (mate->GetPosition() + Vector3(side * u(0.f, 8.f), 0, 0) - player->GetPosition())
                    .Get2D().GetNormalized(stick).GetRotated2D(u(-.15f, .15f));
        charge = u(.15f, .6f);
        pressAt = now + 110;
      }
    }
    const bool press = pressAt && now >= pressAt && now < pressAt + 90;
    if (pressAt && now > pressAt + 1200) {
      pressAt = 0;
      decide = now + 300;
    }
    touch->SubmitSnapshot(stick.coords[0], -stick.coords[1], press ? 4u : 0u, true, charge);
  }

private:
  std::mt19937 rng{23};
  Player* who = nullptr;
  Vector3 stick = Vector3(1, 0, 0);
  float charge = .15f;
  int ticks = 0, had = 0, looked = 0, empty = 0, pressed = 0;
  unsigned long last = 0, decide = 0, pressAt = 0;
};
// 2027.60 UFG_DEFEND_DRILL=hold|tap|second: the computer attacks, the thumb defends. The stick points
// at the man with the ball with the error of a real thumb; Press is held, "tap" tackles when he is
// near, "second" calls the second man as well. Every attack starts with their ball in midfield.
class DefendDrill {
public:
  void Tick(Match* match, Player* player) {
    static const char* mode = std::getenv("UFG_DEFEND_DRILL");
    auto* touch = mode ? blunted::TouchGamepad::GetInstance() : nullptr;
    if (!touch)
      return;
    const unsigned long now = match->GetActualTime_ms();
    if (!match->IsInPlay() || match->IsInSetPiece()) {
      if (start)
        End("dead", now);
      touch->SubmitSnapshot(0, 0, now % 1500 < 90 ? 1u : 0u, true, .25f);
      return;
    }
    const auto u = [this](float a, float b) {
      return std::uniform_real_distribution<float>(a, b)(rng);
    };
    const int us = player->GetTeamID();
    const float side = float(player->GetTeam()->GetSide());  // our goal is at +side
    Player* carrier = match->GetDesignatedPossessionPlayer();
    const bool theirs = carrier && carrier->GetTeamID() != us;
    const bool lost = match->GetLastTouchTeamID() == us;
    if (start && lost && !ours)
      ours = now;
    if (!lost)
      ours = 0;
    if (start && ours && now - ours > (mode[0] == 'w' || mode[0] == 'l' ? 3000u : 700u))
      End("won", now);
    else if (start && now - start > 15000)
      End("time", now);
    if (!start) {
      std::vector<Player*> men;
      match->GetTeam(1 - us)->GetActivePlayers(men);
      Player* best = nullptr;
      const Vector3 at(-side * u(-2.f, 12.f), u(-18.f, 18.f), 0);
      for (Player* p : men)
        if (p->GetFormationEntry().role != e_PlayerRole_GK &&
            (!best || (p->GetPosition() - at).GetLength() < (best->GetPosition() - at).GetLength()))
          best = p;
      best->ResetPosition(at, Vector3(side * pitchHalfW, 0, 0));
      match->GetBall()->SetPosition(at + Vector3(side * .5f, 0, .11f));
      match->GetBall()->SetMomentum(Vector3(side * 2.f, 0, 0));
      best->GetTeam()->SetLastTouchPlayer(best, e_TouchType_Intentional_Nonkicked);
      start = now;
      ours = far = 0;
      near = goalSide = 0;
      return;
    }
    unsigned mask = 0;
    Vector3 stick(0);
    if (mode[0] == 'w' || mode[0] == 'l')
      WatchSlide(match, player, now);
    if (theirs) {
      const Vector3 to = (carrier->GetPosition() + carrier->GetMovement() * .25f - player->GetPosition()).Get2D();
      if (now > errorAt) {
        errorAt = now + (unsigned long)(u(350.f, 900.f));
        error = u(-.35f, .35f);
      }
      const Vector3 aim = to + Vector3(side * 1.2f, 0, 0);
      stick = aim.GetNormalized(Vector3(side, 0, 0)).GetRotated2D(error);
      mask = 512;
      if (mode[0] == 's')
        mask |= 256;
      const float gap = (match->GetBall()->Predict(0) - player->GetPosition()).Get2D().GetLength();
      if (gap < 4.f) {
        near++;
        goalSide += (player->GetPosition().coords[0] - carrier->GetPosition().coords[0]) * side > 0.f;
      }
      // A thumb leaves the button for 60 ms and comes back: the tackle.
      if (mode[0] == 't' || mode[0] == 's') {
        // He sees the button light up and needs a fifth of a second.
        auto* human = dynamic_cast<HumanController*>(player->GetExternalController());
        if (human && human->TackleInReach() && now > tapAt + 600)
          tapAt = now + 200;
        if (now >= tapAt && now < tapAt + 60)
          mask &= ~512u;
      }
      // 2027.60 "wild": slides at any ball within three metres; "light": when the button lights up.
      if (mode[0] == 'w' || mode[0] == 'l') {
        auto* thumb = dynamic_cast<HumanController*>(player->GetExternalController());
        const bool go = mode[0] == 'w' ? gap < 3.f && gap > 1.f : thumb && thumb->SlideInReach();
        if (go && !slider && now > slideAt + 2200)
          slideAt = now + 200;
        if (now >= slideAt && now < slideAt + 50) {
          mask = 32768;
          if (!slider)
            slider = player, slideVictim = carrier, slideTap = now, slideBegan = slideBall = 0;
        }
      }
      // Too far away for a while: the Switch button.
      if (to.GetLength() < 9.f)
        far = 0;
      else if (!far)
        far = now;
      else if (now - far > 350)
        mask |= 32, far = now - far > 440 ? 0 : far;
    }
    touch->SubmitSnapshot(stick.coords[0], -stick.coords[1], mask, true, .25f);
  }

private:
  // From the tap to the slide, to the ball, and until he is on his feet and runs again.
  void WatchSlide(Match* match, Player* player, unsigned long now) {
    if (!slider)
      return;
    const auto doing = slider->GetCurrentFunctionType();
    if (!slideBegan && doing == e_FunctionType_Sliding)
      slideBegan = now;
    if (slideBegan && !slideBall && match->GetLastTouchPlayer() == slider &&
        slider->GetLastTouchTime_ms() >= slideBegan)
      slideBall = now, slideNext = 0;
    Player* by = match->GetLastTouchPlayer();
    if (slideBall && !slideNext && by && by != slider) {
      slideNext = now;
      ((by->GetTeamID() == slider->GetTeamID()) ? nextOurs : nextTheirs)++;
      std::printf("[slnext] %s %lu ms %s ball %.1f m off, fn %d\n", by->GetTeamID() == slider->GetTeamID() ? "ours" : "theirs",
                  now - slideBall, by == slideVictim ? "same" : "other",
                  (match->GetBall()->Predict(0) - slider->GetPosition()).Get2D().GetLength(), int(by->GetCurrentFunctionType()));
    }
    const bool up = slideBegan && doing == e_FunctionType_Movement && now - slideBegan > 650 &&
                    slider->GetMovement().GetLength() > 1.5f;
    if (up || (!slideBegan && now - slideTap > 700)) {
      std::printf("[slide] began %ld ball %ld up %ld mine %d\n", slideBegan ? long(slideBegan - slideTap) : -1L,
                  slideBall ? long(slideBall - slideBegan) : -1L, slideBegan ? long(now - slideBegan) : -1L,
                  match->GetLastTouchTeamID() == slider->GetTeamID());
      slider = nullptr;
    }
  }
  Player *slider = nullptr, *slideVictim = nullptr;
  unsigned long slideNext = 0;
  int nextOurs = 0, nextTheirs = 0;
  unsigned long slideAt = 0, slideTap = 0, slideBegan = 0, slideBall = 0;
  void End(const char* how, unsigned long now) {
    std::printf("[def] %s %lu ms, near %d goalside %d\n", how, now - start, near, goalSide);
    start = 0;
  }
  std::mt19937 rng{31};
  unsigned long start = 0, ours = 0, errorAt = 0, tapAt = 0, far = 0;
  int near = 0, goalSide = 0;
  float error = 0.f;
};
// 2027.60 UFG_CARRY_DRILL: the thumb dribbles at the computer's defence and changes the way every
// second; how long does it keep the ball?
class CarryDrill {
public:
  void Tick(Match* match, Player* player) {
    static const char* on = std::getenv("UFG_CARRY_DRILL");
    auto* touch = on ? blunted::TouchGamepad::GetInstance() : nullptr;
    if (!touch)
      return;
    const unsigned long now = match->GetActualTime_ms();
    if (!match->IsInPlay() || match->IsInSetPiece()) {
      if (start)
        End("dead", now, player);
      touch->SubmitSnapshot(0, 0, now % 1500 < 90 ? 1u : 0u, true, .25f);
      return;
    }
    const auto u = [this](float a, float b) {
      return std::uniform_real_distribution<float>(a, b)(rng);
    };
    const float side = float(-player->GetTeam()->GetSide());
    const bool lost = match->GetLastTouchTeamID() != player->GetTeamID();
    if (start && lost && !theirs) {
      theirs = now;
      Player* by = match->GetLastTouchPlayer();
      if (by && by->GetTeamID() != player->GetTeamID())
        std::printf("[carryloss] fn %d ball %.2f since %ld speed %.1f fast %d turned %.2f after %ld slow %d\n",
                    int(by->GetCurrentFunctionType()), gapBefore, long(now - player->GetLastTouchTime_ms()),
                    player->GetMovement().GetLength(), int(fast), wayBefore, long(now - turnedAt), 0);
        if (std::getenv("UFG_CARRY_TRAIL"))
          for (int i = 0; i < 26; i++)
            std::printf("   %s\n", trail[(trailAt + i) % 26].c_str());
    }
    gapBefore = (match->GetBall()->Predict(0) - player->GetPosition()).Get2D().GetLength();
    wayBefore = std::fabs((match->GetBall()->Predict(0) - player->GetPosition()).Get2D().GetAngle2D(stick));
    if (now % 80 == 0) {
      const Vector3 ball = (match->GetBall()->Predict(0) - player->GetPosition()).Get2D();
      const Vector3 rolls = match->GetBall()->GetMovement().Get2D(), run = player->GetMovement().Get2D();
      char line[160];
      std::snprintf(line, sizeof line, "fn%2d f%2d/%2d v %.1f run/stick %+.1f ball %.2f ball/stick %+.1f rolls %.1f way %+.1f riv %.1f %c%c%c%c want %.1f %+.1f",
                    int(player->GetCurrentFunctionType()), player->GetFrameNum(), player->GetTouchFrame(),
                    run.GetLength(), run.GetAngle2D(stick), ball.GetLength(), ball.GetAngle2D(stick), rolls.GetLength(),
                    rolls.GetAngle2D(stick), player->GetClosestOpponentDistance(), player->HasPossession() ? 'P' : '-',
                    match->GetDesignatedPossessionPlayer() == player ? 'D' : '-', AI_UseCloseTouchControl(player) ? 'C' : '-',
                    match->GetBestPossessionTeamID() == player->GetTeamID() ? 'T' : '-',
                    player->GetController()->GetFloatVelocity(), player->GetController()->GetDirection().GetAngle2D(stick));
      const bool idle = start && !lost && ball.GetLength() < 1.2f && now - player->GetLastTouchTime_ms() > 700 &&
                        player->GetCurrentFunctionType() != e_FunctionType_Trip;
      if (idle && !idled && std::getenv("UFG_CARRY_TRAIL")) {
        std::printf("[carryidle] %.2f m\n", ball.GetLength());
        for (int i = 12; i < 26; i++)
          std::printf("   %s\n", trail[(trailAt + i) % 26].c_str());
      }
      idled = idle;
      trail[(trailAt++) % 26] = line;
    }
    // How long until the ball rolls where the thumb points now.
    if (start && !lost && turning) {
      const Vector3 rolls = match->GetBall()->GetMovement().Get2D();
      if (rolls.GetLength() > 1.f && std::fabs(rolls.GetAngle2D(stick)) < .3f) {
        std::printf("[carryturn] %lu ms angle %.2f gap %.2f fast %d\n", now - turnedAt, turning, turnGap, int(fast));
        turning = 0.f;
      }
    }
    if (start && !lost) {
      const float v = player->GetMovement().GetLength();
      Player* rival = AI_GetClosestPlayer(match->GetTeam(1 - player->GetTeamID()), player->GetPosition(), false);
      const int c = (v < 3.8f ? 0 : v < 5.8f ? 1 : 2) * 2 + (rival && (rival->GetPosition() - player->GetPosition()).GetLength() < 3.f);
      if (player->GetCurrentFunctionType() != e_FunctionType_Trip)
        gapSum[c] += gapBefore, gapCount[c]++, gapFar[c] += gapBefore > 1.2f;
      if (player->GetLastTouchTime_ms() != touchBefore) {
        if (touchBefore)
          touches[c]++;
        touchBefore = player->GetLastTouchTime_ms();
      }
      if (++shown % 6000 == 0)
        for (int i = 0; i < 6; i++)
          std::printf("[carrygap] speed %d near %d: gap %.2f far %.0f%% seconds %.0f touches/s %.2f\n", i / 2, i % 2,
                      gapSum[i] / std::max(gapCount[i], 1), 100.f * gapFar[i] / std::max(gapCount[i], 1), gapCount[i] * .01f,
                      touches[i] * 100.f / std::max(gapCount[i], 1));
    }
    if (!lost)
      theirs = 0;
    if (start && theirs && now - theirs > 500)
      End("lost", now, player);
    else if (start && (now - start > 12000 || player->GetPosition().coords[0] * side > pitchHalfW - 17.f))
      End("kept", now, player);
    if (!start) {
      from = Vector3(side * u(-16.f, 2.f), u(-20.f, 20.f), 0);
      player->ResetPosition(from, Vector3(side * pitchHalfW, 0, 0));
      match->GetBall()->SetPosition(from + Vector3(side * .5f, 0, .11f));
      match->GetBall()->SetMomentum(Vector3(side * 2.f, 0, 0));
      player->GetTeam()->SetLastTouchPlayer(player, e_TouchType_Intentional_Nonkicked);
      start = now;
      theirs = turnAt = 0;
    }
    if (now > turnAt) {
      turnAt = now + (unsigned long)(u(600.f, 1500.f));
      turnedAt = now;
      stick = Vector3(side, -.02f * player->GetPosition().coords[1], 0).GetNormalized(Vector3(side, 0, 0)).GetRotated2D(u(-.9f, .9f));
      fast = u(0.f, 1.f) < .5f;
      if (turning)
        std::printf("[carryturn] never angle %.2f gap %.2f fast %d\n", turning, turnGap, int(fast));
      turning = std::fabs(match->GetBall()->GetMovement().Get2D().GetAngle2D(stick)), turnGap = gapBefore;
      if (turning < .5f || lost)
        turning = 0.f;
    }
    touch->SubmitSnapshot(stick.coords[0], -stick.coords[1], fast ? 16u : 0u, true, .25f);
  }

private:
  void End(const char* how, unsigned long now, Player* player) {
    std::printf("[carry] %s %lu ms, %.1f m\n", how, (theirs ? theirs : now) - start,
                (player->GetPosition() - from).coords[0] * -player->GetTeam()->GetSide());
    start = 0;
  }
  std::mt19937 rng{47};
  unsigned long start = 0, theirs = 0, turnAt = 0;
  bool fast = false;
  float gapBefore = 0.f, wayBefore = 0.f, turning = 0.f, turnGap = 0.f;
  bool idled = false;
  unsigned long turnedAt = 0, touchBefore = 0;
  double gapSum[6] = {};
  std::array<std::string, 26> trail;
  unsigned trailAt = 0;
  int gapCount[6] = {}, gapFar[6] = {}, touches[6] = {}, shown = 0;
  Vector3 from, stick = Vector3(1, 0, 0);
};
class ControlProbe {
public:
  void Tick(Match* match, Player* player, IHIDevice* hid) {
    static const bool on = std::getenv("UFG_CONTROL_PROBE") != nullptr;
    drill.Tick(match, player);
    passDrill.Tick(match, player);
    throughDrill.Tick(match, player);
    defendDrill.Tick(match, player);
    carryDrill.Tick(match, player);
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
    if (match->IsInPlay() && !match->IsInSetPiece()) {
      const float away = (match->GetBall()->Predict(0) - player->GetPosition()).Get2D().GetLength();
      if (player->HasPossession()) {
        withBall++;
        ballAway += away;
        if (away > 1.2f)
          ballFar++;
      }
      const bool theirs = match->GetLastTouchTeamID() == 1 - player->GetTeamID();
      if (theirs && !wasTheirs) {
        taken++;
        if (Player* thief = match->GetLastTouchPlayer())
          how[std::string("clip") + std::to_string(int(thief->GetCurrentFunctionType())) +
              (thief->GetLastTouchType() == e_TouchType_Accidental ? " bounce" : " played") +
              (away < .8f ? " at the feet" : away < 1.5f ? " a step away" : " far away")]++;
      }
      wasTheirs = theirs;
    }
    static const bool defends = std::getenv("UFG_HOST_PRESS") != nullptr;
    if (now - ours > 1000 && !defends) {
      match->GetBall()->SetPosition(player->GetPosition() + player->GetDirectionVec() * .7f +
                                    Vector3(0, 0, .11f));
      match->GetBall()->SetMomentum(player->GetMovement() * 1.1f);
      player->GetTeam()->SetLastTouchPlayer(player, e_TouchType_Intentional_Nonkicked);
      ours = now;
    }
    // Press: how long the computer keeps the ball against a held Press button.
    if (hid->GetButton(e_ButtonFunction_Pressure) && match->IsInPlay() && !match->IsInSetPiece()) {
      const bool theirs = match->GetLastTouchTeamID() == 1 - player->GetTeamID();
      if (theirs && !theirSince)
        theirSince = now;
      if (theirs)
        pressing++;
      if (!theirs && theirSince) {
        if (now - theirSince > 300)
          Add(wins, long(now - theirSince));
        theirSince = 0;
      }
    } else if (!match->IsInPlay() || match->IsInSetPiece()) {
      theirSince = 0;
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
    // 2027.55: where his passes end: with the man they were meant for, another one of his team,
    // an opponent, or out of play.
    if (const unsigned long stamp = player->GetTeam()->GetMobilePassStamp(); stamp != passStamp) {
      passStamp = stamp;
      passFrom = match->GetLastTouchPlayer();
      passTo = player->GetTeam()->GetMobileIncomingPlayer();
      passAt = passTo && passFrom ? now : 0;
      if (passAt)
        passStart = passTo->GetPosition();
      if (passAt)
      {
        passLength = (passTo->GetPosition() - passFrom->GetPosition()).Get2D().GetLength();
        passSpeed = passBent = 0;
        std::vector<Player*> theirs;
        match->GetTeam(1 - player->GetTeamID())->GetActivePlayers(theirs);
        passRisk = MobileInterceptRisk(passFrom->GetPosition(),
                                       passTo->GetPosition() + passTo->GetMovement() * .35f, theirs);
        if (passDrill.meant)
          ends[passTo == passDrill.meant ? "went to the man he pointed at" : "went to another man"]++;
        if (std::getenv("UFG_PASS_LOG") && passDrill.meant && passTo != passDrill.meant) {
          const Vector3 to = (passDrill.meant->GetPosition() - passFrom->GetPosition()).Get2D(),
                        lead = to + passDrill.meant->GetMovement() * .35f;
          SDL_Log("[other] %s: meant %.1f m off %.0f deg lane %.2f landing %.2f, given %.1f m off %.0f deg lane %.2f landing %.2f",
                  passDrill.high ? "high" : "low", to.GetLength(), std::fabs(stick.GetAngle2D(to)) * 57.3f,
                  MobileInterceptRisk(passFrom->GetPosition(), passFrom->GetPosition() + lead, theirs),
                  MobileLandingRisk(passFrom->GetPosition(), passFrom->GetPosition() + lead, theirs), passLength,
                  std::fabs(stick.GetAngle2D((passTo->GetPosition() - passFrom->GetPosition()).Get2D())) * 57.3f, passRisk,
                  MobileLandingRisk(passFrom->GetPosition(), passTo->GetPosition() + passTo->GetMovement() * .35f, theirs));
        }
        passStick = std::fabs(stick.GetAngle2D((passTo->GetPosition() - passFrom->GetPosition()).Get2D())) * 57.3f;
      }
    } else if (passAt) {
      if (std::getenv("UFG_RUN_LOG") && (now - passAt) % 100 == 0) {
        const Vector3 me = passTo->GetPosition(), b = match->GetBall()->Predict(0);
        const float s = float(-player->GetTeam()->GetSide());
        SDL_Log("[run] +%lu he %.1f %.1f v %.1f (fwd %.1f) clip %d frame %d | ball %.1f away %.1f m/s z %.2f | designated %d stick %.1f %.1f",
                now - passAt, me.coords[0] * s, me.coords[1], passTo->GetMovement().GetLength(),
                passTo->GetMovement().coords[0] * s, int(passTo->GetCurrentFunctionType()),
                passTo->GetCurrentFrame(), (b - me).Get2D().GetLength(), match->GetBall()->GetMovement().GetLength(),
                b.coords[2], int(match->GetDesignatedPossessionPlayer() == passTo), stick.coords[0] * s, stick.coords[1]);
      }
      if (!passSpeed && now - passAt > 40) {
        const Vector3 go = match->GetBall()->GetMovement().Get2D();
        passSpeed = go.GetLength();
        passBent = go.GetAngle2D((passTo->GetPosition() - match->GetBall()->Predict(0)).Get2D()) * 57.3f;
      }
      Player* toucher = match->GetLastTouchPlayer();
      const char* end = !match->IsInPlay() || match->IsInSetPiece() ? "out of play"
                        : toucher && toucher != passFrom
                            ? (toucher == passTo ? "arrived"
                               : toucher->GetTeamID() == player->GetTeamID() ? "another mate" : "intercepted")
                        : now - passAt > 6000 ? "nobody" : nullptr;
      if (end) {
        // 2027.60: how far in front of him he met the ball, and how fast he was running then
        if (std::strcmp(end, "arrived") == 0) {
          const float side = float(-player->GetTeam()->GetSide());
          leads.push_back((passTo->GetPosition() - passStart).coords[0] * side);
          runs.push_back(passTo->GetMovement().Get2D().GetLength());
          times.push_back(float(now - passAt));
          if (std::getenv("UFG_PASS_LOG"))
            SDL_Log("[lead] %.1f m forward, %.1f m in all, running %.1f m/s, after %lu ms", leads.back(),
                    (passTo->GetPosition() - passStart).Get2D().GetLength(), runs.back(), now - passAt);
        }
        if (std::getenv("UFG_PASS_LOG"))
          SDL_Log("[passlog] %.1f m, %.1f m/s, arrives with %.1f after %lu ms, risk %.2f, stick off %.0f, aim off %.0f%s: %s",
                  passLength, passSpeed, passLast, now - passAt, passRisk, passStick, passBent,
                  !passDrill.meant ? "" : passTo != passDrill.meant ? passDrill.high ? ", high, not him" : ", not him"
                  : passDrill.high ? ", high" : "", end);
        ends[std::string(passLength < 15.f ? "short" : passLength < 28.f ? "middle" : "long") + " " + end]++;
        passAt = 0;
      }
      passLast = match->GetBall()->GetMovement().GetLength();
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
    line("press", "won after", wins);
    if (pressing)
      SDL_Log("[control] press: %.1f s of their ball, won %d times", pressing * .01, int(wins.size()));
    if (withBall)
      SDL_Log("[control] ball: %.1f s with it, %.2f m from him, %.0f%% of the time > 1.2 m, taken %.1f times per minute",
              withBall * .01, ballAway / withBall, 100. * ballFar / withBall, taken / (withBall / 6000.));
    for (const auto& h : how)
      SDL_Log("[control] taken by %s: %d", h.first.c_str(), h.second);
    if (ticks)
      SDL_Log("[control] receiver: n=%d standing %.0f%% of the time, %.1f m/s on average", ticks,
              100. * waited / ticks, speeds / ticks);
    for (const auto& w : why)
      if (w.second * 20 > waited)
        SDL_Log("[control] standing because %s: %.0f%%", w.first.c_str(), 100. * w.second / waited);
    for (const auto& e : ends)
      SDL_Log("[control] pass %s: %d", e.first.c_str(), e.second);
    const auto spread = [](const char* what, std::vector<float> v) {
      if (v.empty())
        return;
      std::sort(v.begin(), v.end());
      SDL_Log("[control] %s: n=%d p20=%.1f median=%.1f p80=%.1f", what, int(v.size()),
              v[v.size() / 5], v[v.size() / 2], v[v.size() * 4 / 5]);
    };
    spread("met forward of where he was, m", leads);
    spread("running when he met it, m/s", runs);
    spread("time to the mate, ms", times);
    SDL_Log("[control] match time %.1f s", last * .001);
    SDL_Log("[control] passes not played within 2 s: %d", lost);
  }
  ShotDrill drill;
  PassDrill passDrill;
  ThroughDrill throughDrill;
  DefendDrill defendDrill;
  CarryDrill carryDrill;
  std::vector<float> leads, runs, times;
  Vector3 passStart = Vector3(0);
  Player* who = nullptr;
  Vector3 held = Vector3(0);
  unsigned long ours = 0, last = 0, stickSince = 0, passSince = 0, passTouch = 0, reactSince = 0;
  int lastFrame = 0, stickState = 0, passState = 0, samples = 0, lost = 0;
  int waited = 0, ticks = 0, withBall = 0, ballFar = 0, taken = 0;
  double ballAway = 0;
  bool wasTheirs = false;
  std::map<std::string, int> how;
  double speeds = 0;
  std::map<std::string, int> why;
  std::map<std::string, int> ends;
  Player *passFrom = nullptr, *passTo = nullptr;
  unsigned long passStamp = 0, passAt = 0;
  float passLength = 0, passSpeed = 0, passLast = 0, passRisk = 0, passStick = 0, passBent = 0;
  std::vector<long> wins;
  unsigned long theirSince = 0;
  int pressing = 0;
  std::vector<long> turns[3], passes[3], reacts[3];
};
}  // namespace ufg
#endif
