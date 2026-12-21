// UFG_MODIFIED_NOTICE: UFG Football 2027 cinematic trailer director, 2026-12-04.
// Included once at the end of match.cpp. A real CPU-vs-CPU match (Real Madrid - FC Barcelona)
// with a scripted presentation, one scripted attack by Cristiano Ronaldo, a slow-motion goal
// into the top corner, the native goal celebration and an end card.
namespace {
using namespace ufg::trailer;
inline Vector3 TrailerFlat(Vector3 v) {
  v.coords[2] = 0;
  return v;
}
inline float TrailerDistance2D(const Vector3& a, const Vector3& b) {
  return (a - b).Get2D().GetLength();
}
// Defensive order used to cast the opponents: centre-backs first, then full-backs, ...
inline int TrailerDefensiveRank(e_PlayerRole role) {
  switch (role) {
    case e_PlayerRole_CB: return 0;
    case e_PlayerRole_LB:
    case e_PlayerRole_RB: return 1;
    case e_PlayerRole_DM: return 2;
    case e_PlayerRole_CM: return 3;
    default: return 4;
  }
}
}  // namespace

void Match::StartTrailerAttack() {
  auto& T = trailer;
  ufg::crash::Notef("trailer: attack setup at %lu ms", actualTime_ms);  // 2027.27
  T.stage = 2;
  T.phase = 0;
  T.attackStart = actualTime_ms;
  T.cutTime = T.shotCommand = T.shotTouch = 0;
  T.phaseStart = actualTime_ms;
  T.targets.clear();
  T.camValid = false;
  T.lastShot = -1;
  EnvironmentManager::GetInstance().SetGameTimeScale(1.f);

  // Cristiano Ronaldo (database id 101); any Real Madrid forward otherwise.
  T.ronaldo = nullptr;
  // The attacking side is Ronaldo's (home in the trailer); Real Madrid otherwise.
  int realTeam = 0;
  for (int t = 0; t < 2; t++)
    if (matchData->GetTeamData(t)->GetDatabaseID() == RealMadrid)
      realTeam = t;
  for (int t = 0; t < 2; t++)
    for (const auto& p : teams[t]->GetAllPlayers())
      if (p->IsActive() && p->GetPlayerData() && p->GetPlayerData()->GetDatabaseID() == Ronaldo)
        realTeam = t;
  std::vector<Player*> own, opp;
  teams[realTeam]->GetActivePlayers(own);
  teams[1 - realTeam]->GetActivePlayers(opp);
  for (auto* p : own)
    if (p->GetPlayerData() && p->GetPlayerData()->GetDatabaseID() == Ronaldo)
      T.ronaldo = p;
  if (!T.ronaldo)
    for (auto* p : own)
      if (p->GetFormationEntry().role != e_PlayerRole_GK &&
          (!T.ronaldo || AI_GetMindSet(p->GetFormationEntry().role) >
                             AI_GetMindSet(T.ronaldo->GetFormationEntry().role)))
        T.ronaldo = p;
  if (!T.ronaldo) {
    T.finished = true;
    return;
  }
  const float a = -teams[realTeam]->GetSide();
  T.attack = a;
  auto P = [a](float x, float y) { return Vector3(a * x, y, 0); };
  const Vector3 ronaldoPos = P(19.5f, -11.f);
  const Vector3 ballPos = ronaldoPos + Vector3(a * .75f, 0, .11f);
  T.corner = TopCorner(a, ronaldoPos.coords[1]);
  const Vector3 goal = P(52.5f, 0);

  // Real Madrid: Ronaldo on the ball, two runners attacking the box, the rest following.
  struct Slot {
    Vector3 start, target;
    float velocity;
  };
  const Slot attackers[] = {{P(23.f, 4.5f), P(40.f, 2.5f), sprintVelocity},
                            {P(16.f, 14.f), P(36.f, 10.5f), sprintVelocity},
                            {P(9.f, -3.f), P(22.f, -5.f), walkVelocity},
                            {P(7.f, 8.f), P(19.f, 7.f), walkVelocity},
                            {P(3.f, -14.f), P(14.f, -17.f), dribbleVelocity},
                            {P(-6.f, 0.f), P(2.f, -2.f), dribbleVelocity},
                            {P(-8.f, 12.f), P(0.f, 13.f), dribbleVelocity},
                            {P(-12.f, -6.f), P(-4.f, -7.f), dribbleVelocity},
                            {P(-10.f, -22.f), P(-2.f, -24.f), dribbleVelocity}};
  // FC Barcelona: one centre-back steps up to Ronaldo, the back line drops, midfielders chase.
  const Slot defenders[] = {{P(34.5f, 2.5f), P(44.f, .5f), walkVelocity},
                            {P(32.f, -20.f), P(43.f, -11.f), walkVelocity},
                            {P(31.f, 16.f), P(42.f, 8.f), walkVelocity},
                            {P(15.f, -5.f), P(32.f, -6.f), sprintVelocity},
                            {P(12.f, 6.f), P(30.f, 2.f), sprintVelocity},
                            {P(9.f, -17.f), P(26.f, -14.f), walkVelocity},
                            {P(4.f, 9.f), P(16.f, 7.f), walkVelocity},
                            {P(2.f, -6.f), P(12.f, -6.f), dribbleVelocity},
                            {P(0.f, 18.f), P(8.f, 14.f), dribbleVelocity}};

  SetBallRetainer(nullptr);
  mentalImages.clear();
  T.ronaldo->ResetPosition(ronaldoPos, ronaldoPos + Vector3(a * 10.f, 1.f, 0));
  size_t slot = 0;
  for (auto* p : own) {
    if (p == T.ronaldo)
      continue;
    if (p->GetFormationEntry().role == e_PlayerRole_GK) {
      p->ResetPosition(P(-47.5f, 0.f), ballPos);
      continue;
    }
    const Slot& s = attackers[std::min(slot++, std::size(attackers) - 1)];
    p->ResetPosition(s.start, s.target);
    T.targets[p->GetID()] = {s.target, s.velocity};
  }
  std::vector<Player*> backs;
  for (auto* p : opp)
    if (p->GetFormationEntry().role != e_PlayerRole_GK)
      backs.push_back(p);
  std::stable_sort(backs.begin(), backs.end(), [](Player* x, Player* y) {
    return TrailerDefensiveRank(x->GetFormationEntry().role) <
           TrailerDefensiveRank(y->GetFormationEntry().role);
  });
  T.defender = backs.empty() ? nullptr : backs.front();
  slot = 0;
  for (auto* p : opp) {
    if (p->GetFormationEntry().role == e_PlayerRole_GK) {
      p->ResetPosition(P(53.4f, T.corner.coords[1] * .25f), ballPos);
      T.keeper = p;
      continue;
    }
    if (p == T.defender) {
      p->ResetPosition(P(30.f, -8.6f), ronaldoPos);
      continue;
    }
    const Slot& s = defenders[std::min(slot++, std::size(defenders) - 1)];
    p->ResetPosition(s.start, goal);
    T.targets[p->GetID()] = {s.target, s.velocity};
  }
  ball->SetPosition(ballPos);
  ball->SetMomentum(Vector3(a * 1.5f, 0, 0));
  designatedPossessionPlayer = T.ronaldo;
  ufg::crash::Notef("trailer: attack started at %lu ms", actualTime_ms);
  printf("[trailer] attack: ronaldo db %d id %d at (%.1f, %.1f), defender %d, corner (%.1f, %.1f, %.2f)\n",
         T.ronaldo->GetPlayerData()->GetDatabaseID(), T.ronaldo->GetID(), ronaldoPos.coords[0], ronaldoPos.coords[1],
         T.defender ? T.defender->GetID() : -1, T.corner.coords[0], T.corner.coords[1],
         T.corner.coords[2]);
}

void Match::ProcessTrailer() {
  auto& T = trailer;
  const unsigned long t = actualTime_ms;
  auto& clock = EnvironmentManager::GetInstance();
  // Rates for the UI, which draws the fades between its 10 Hz snapshots (per game ms).
  struct RateGuard {
    TrailerState& s;
    unsigned long t;
    float black, card;
    ~RateGuard() {
      if (s.lastTick && t > s.lastTick) {
        s.blackRate = (s.black - black) / float(t - s.lastTick);
        s.cardRate = (s.cardAlpha - card) / float(t - s.lastTick);
      }
      s.lastTick = t;
    }
  } rateGuard{T, t, T.black, T.cardAlpha};
  if (T.stage == 0) {
    T.black = PresentationBlack(t);
    T.card = t < TitleEnd ? 1 : 0;
    T.cardAlpha = TitleAlpha(t);
    if (!IsMobilePreMatchPresentationActive()) {
      T.stage = 1;
      ufg::crash::Notef("trailer: walk-out over at %lu ms, waiting for the kick-off", t);
    }
  }
  if (T.stage == 1) {
    T.black = 1.f;
    T.card = 0;
    if (IsInPlay() && !IsInSetPiece() && matchPhase == e_MatchPhase_1stHalf && !IsGoalScored()) {
      if (!T.liveSince)
        T.liveSince = t;
      if (t - T.liveSince >= AttackDelay)
        StartTrailerAttack();
    } else
      T.liveSince = 0;
  }
  if (T.stage == 2) {
    T.card = 0;
    T.black = 1.f - Smooth((float(t) - float(T.attackStart) - 150.f) / 700.f);
    Player* R = T.ronaldo;
    const float a = T.attack;
    const float goalX = a * pitchHalfW;
    const Vector3 b = ball->Predict(0);
    float target = 1.f;
    if (IsGoalScored()) {
      T.stage = 3;
      T.phase = 5;
      ufg::crash::Notef("trailer: goal at %lu ms", t);
      printf("[trailer] goal at %lu ms (attack +%lu ms), ball (%.2f, %.2f, %.2f)\n", t,
             t - T.attackStart, b.coords[0], b.coords[1], b.coords[2]);
    } else if (T.phase == 0) {
      const bool withBall = TrailerDistance2D(R->GetPosition(), b) < 1.6f;  // 2027.26
      if (T.defender && withBall &&
          (TrailerDistance2D(R->GetPosition(), T.defender->GetPosition()) < 4.4f ||
           R->GetPosition().coords[0] * a > T.defender->GetPosition().coords[0] * a - 1.f)) {
        T.phase = 1;
        T.cutTime = t;
        T.cutFrom = R->GetPosition();
        T.cutDirection = Vector3(a * .62f, R->GetPosition().coords[1] < 0 ? .78f : -.78f, 0).GetNormalized();
        printf("[trailer] cut at (%.1f, %.1f)\n", T.cutFrom.coords[0], T.cutFrom.coords[1]);
        T.ballCut = false;
      } else if (t - T.attackStart > 5000 && !T.defender) {
        T.phase = 1;
        T.cutTime = t;
        T.cutFrom = R->GetPosition();
        T.cutDirection = Vector3(a, 0, 0);
      }
    } else if (T.phase == 1) {
      // The touch of the cut: the ball goes inside with him (the dummy sells the outside).
      if (!T.ballCut && t - T.cutTime >= 110 && TrailerDistance2D(R->GetPosition(), b) < 1.6f) {
        T.ballCut = true;
        ball->SetMomentum(T.cutDirection * 6.2f);
        T.ronaldo->GetTeam()->SetLastTouchPlayer(T.ronaldo, e_TouchType_Intentional_Nonkicked);
      }
      const Vector3 toGoal = TrailerFlat(T.corner - R->GetPosition()).GetNormalized(Vector3(a, 0, 0));
      const bool square =
          R->GetDirectionVec().GetDotProduct(toGoal) > .86f || t - T.cutTime > 2400;
      if ((t - T.cutTime > 1500 || R->GetPosition().coords[0] * a > 32.f) && square &&
          TrailerDistance2D(R->GetPosition(), b) < 1.3f) {
        T.phase = 2;
        T.shotCommand = t;
        printf("[trailer] shot command at (%.1f, %.1f), ball %.1f m away\n", R->GetPosition().coords[0],
               R->GetPosition().coords[1], TrailerDistance2D(R->GetPosition(), b));
      }
    } else if (T.phase == 2) {
      if (R->GetCurrentFunctionType() == e_FunctionType_Shot || T.shotTouch)
        target = TimeScale(1);  // the swing of the leg, in slow motion
      if (!T.shotTouch && R->GetLastTouchTime_ms() > T.shotCommand &&
          ball->GetMovement().GetLength() > 12.f) {
        T.shotTouch = t;
        // Solve the kick velocity against the ball's own drag/spin/gravity prediction, so the
        // flight is physically consistent and ends in the top corner.
        Vector3 m = ball->GetMovement();
        const float speed = std::clamp(m.GetLength(), 26.f, 30.f);
        Vector3 aim = TrailerFlat(T.corner - b).GetNormalized(Vector3(a, 0, 0));
        m = aim * speed * .97f + Vector3(0, 0, speed * .16f);
        for (int iteration = 0; iteration < 10; iteration++) {
          ball->SetMomentum(m);
          Vector3 previous = ball->Predict(0);
          bool crossed = false;
          for (int ms = 10; ms < int(ballPredictionSize_ms); ms += 10) {
            const Vector3 next = ball->Predict(ms);
            if ((previous.coords[0] - goalX) * (next.coords[0] - goalX) <= 0 &&
                std::fabs(next.coords[0] - previous.coords[0]) > 1e-5f) {
              const float k = (goalX - previous.coords[0]) / (next.coords[0] - previous.coords[0]);
              const Vector3 at = previous * (1 - k) + next * k;
              const float seconds = std::max(.12f, (ms - 10 + k * 10) * .001f);
              m.coords[1] += (T.corner.coords[1] - at.coords[1]) / seconds;
              m.coords[2] += (T.corner.coords[2] - at.coords[2]) / seconds;
              crossed = true;
              break;
            }
            previous = next;
          }
          if (!crossed)
            m = m * 1.08f;
        }
        ball->SetMomentum(m);
        ball->SetRotation(0, a * 18.f, -a * 9.f);  // visible curl
        SetKeeperBeatenShot(R->GetLastTouchTime_ms());  // he dives, the glove misses
        printf("[trailer] shot touch: speed %.1f m/s\n", m.GetLength());
      }
      if (T.shotTouch && t - T.shotTouch >= 240) {
        T.phase = 3;
        T.phaseStart = t;
      }
      if (!T.shotTouch && t - T.shotCommand > 2600) {  // never got the shot away: try again
        printf("[trailer] shot not taken, restarting the attack\n");
        StartTrailerAttack();
        return;
      }
    } else if (T.phase == 3) {
      if (std::fabs(b.coords[0] - goalX) < 10.5f) {
        T.phase = 4;
        T.phaseStart = t;
      }
    } else if (T.phase == 4) {
      target = TimeScale(3);
      if (std::fabs(b.coords[0] - goalX) < .7f || b.coords[0] * a > pitchHalfW) {
        T.phase = 5;
        T.phaseStart = t;
      }
    }
    if (T.stage == 2 && T.phase >= 3 && T.phase <= 4 && (t / 10) % 8 == 0 &&
        b.coords[0] * a < pitchHalfW - 1.f) {
      // Gentle correction during the flight (the keeper's dive or a bounce never decides it).
      Vector3 m = ball->GetMovement();
      Vector3 previous = b;
      for (int ms = 10; ms < int(ballPredictionSize_ms); ms += 10) {
        const Vector3 next = ball->Predict(ms);
        if ((previous.coords[0] - goalX) * (next.coords[0] - goalX) <= 0 &&
            std::fabs(next.coords[0] - previous.coords[0]) > 1e-5f) {
          const float k = (goalX - previous.coords[0]) / (next.coords[0] - previous.coords[0]);
          const Vector3 at = previous * (1 - k) + next * k;
          const float seconds = std::max(.05f, (ms - 10 + k * 10) * .001f);
          m.coords[1] += (T.corner.coords[1] - at.coords[1]) / seconds * .8f;
          m.coords[2] += (T.corner.coords[2] - at.coords[2]) / seconds * .8f;
          ball->SetMomentum(m);
          break;
        }
        previous = next;
      }
    }
    // Lost the ball or stalled: under a short black, run the attack again.
    if (T.stage == 2 && T.phase < 2 && t - T.attackStart > 9000) {
      printf("[trailer] attack stalled, restarting\n");
      StartTrailerAttack();
      return;
    }
    if (std::getenv("UFG_TRAILER_DEBUG") && T.stage == 2 &&
        (t / 10) % (T.phase >= 3 ? 3 : 15) == 0 && T.defender)
      printf("[trailer-debug] +%lu ph%d R(%.1f,%.1f) v%.1f D(%.1f,%.1f) B(%.1f,%.1f,%.1f) poss%d K(%.1f,%.1f) kf%d\n",
             t - T.attackStart, T.phase, R->GetPosition().coords[0], R->GetPosition().coords[1],
             R->GetFloatVelocity(), T.defender->GetPosition().coords[0],
             T.defender->GetPosition().coords[1], b.coords[0], b.coords[1], b.coords[2],
             R->HasPossession() ? 1 : 0, T.keeper ? T.keeper->GetPosition().coords[0] : 0.f,
             T.keeper ? T.keeper->GetPosition().coords[1] : 0.f,
             T.keeper ? int(T.keeper->GetCurrentFunctionType()) : -1);
    // "Slow, then sharply fast": slowing eases in over a few ticks, speeding up is instant.
    const float current = clock.GetGameTimeScale();
    clock.SetGameTimeScale(target >= current ? target : current + (target - current) * .45f);
  }
  if (T.stage == 3) {
    clock.SetGameTimeScale(1.f);
    T.black = 0.f;
    T.card = 0;
    if (IsGoalScored() && goalScoredTimer + 1700 >= ufg::GoalStyleWipe(GetGoalCelebrationStyle())) {
      T.stage = 4;
      T.endStart = t;
    }
    if (!IsGoalScored() && t - T.attackStart > 20000) {  // safety: never hang in the trailer
      T.stage = 4;
      T.endStart = t;
    }
  }
  if (T.stage == 4) {
    clock.SetGameTimeScale(1.f);
    const float e = float(t - T.endStart);
    T.black = Smooth(e / 900.f);
    T.card = 2;
    T.cardAlpha = Smooth((e - 1100.f) / 1000.f) * (1.f - Smooth((e - float(EndCard) + 900.f) / 800.f));
    if (t - T.endStart >= EndCard) {
      T.finished = true;
      clock.SetGameTimeScale(1.f);
    }
  }
}

bool Match::TrailerCommand(Player* player, std::vector<PlayerCommand>& commandQueue) {
  auto& T = trailer;
  if (!T.active || T.stage != 2 || !IsInPlay() || IsInSetPiece() || IsGoalScored())
    return false;
  const float a = T.attack;
  const Vector3 ballPos = ball->Predict(0);
  auto move = [&](const Vector3& to, float velocity, const Vector3& lookAt) {
    PlayerCommand command;
    command.desiredFunctionType = e_FunctionType_Movement;
    command.useDesiredMovement = true;
    Vector3 d = TrailerFlat(to - player->GetPosition());
    if (d.GetLength() < .6f)
      velocity = idleVelocity;
    command.desiredDirection = d.GetNormalized(player->GetDirectionVec());
    command.desiredVelocityFloat = velocity;
    command.useDesiredLookAt = true;
    command.desiredLookAt = lookAt;
    commandQueue.push_back(command);
  };  if (player->GetFormationEntry().role == e_PlayerRole_GK) {
    // Once the shot is away the keeper's own save logic takes over: it picks the dive. The
    // forced "beaten" roll (set at the strike) makes the glove miss.
    if (T.shotTouch)
      return false;
    if (player == T.keeper) {
      // Set on his line, a step towards the far post: the shot is in reach of a full dive.
      const Vector3 spot(a * 53.4f, T.corner.coords[1] * .25f, 0);
      move(spot, dribbleVelocity, ballPos);
      return true;
    }
    return false;
  }

  if (player == T.ronaldo) {
    const Vector3 at = player->GetPosition();
    if (T.phase == 0) {
      // Run at the defender, slightly to his outside, with the ball at the feet.
      Vector3 aim = T.defender ? T.defender->GetPosition() +
                                     Vector3(0, at.coords[1] < 0 ? -1.3f : 1.3f, 0)
                               : at + Vector3(a * 10.f, 0, 0);
      // 2027.26: collect the ball first - he used to run at the defender without it, half the
      // trailers then stalled (ball left at the start, cut without the ball, 9 s restart).
      const Vector3 toBall = TrailerFlat(ballPos - at);
      if (!player->HasPossession() && toBall.GetLength() > .9f)
        aim = ballPos - TrailerFlat(aim - ballPos).GetNormalized(Vector3(a, 0, 0)) * .35f;
      move(aim, walkVelocity, aim + Vector3(a * 6.f, 0, 0));
    } else if (T.phase == 1) {
      // The cut inside, then the run bends towards goal so he is square for the shot.
      const float bend = Smooth((float(actualTime_ms) - float(T.cutTime) - 450.f) / 700.f);
      const Vector3 toGoal = TrailerFlat(T.corner - at).GetNormalized(Vector3(a, 0, 0));
      const Vector3 heading = (T.cutDirection * (1.f - bend) + toGoal * bend).GetNormalized(toGoal);
      const Vector3 toBall = TrailerFlat(ballPos - at);
      // 2027.26: a loose ball is approached from behind (towards goal); "ball + 1.5 m along the
      // heading" lay on top of him when the ball was behind him, and he stood still for good.
      const bool ahead = toBall.GetDotProduct(heading) > 0;
      const Vector3 aim = toBall.GetLength() <= 1.4f ? at + heading * 8.f
                          : ahead ? ballPos + heading * 1.5f
                                  : ballPos - heading * .45f;
      move(aim, walkVelocity, at + heading * 12.f);
    } else if (T.phase == 2 && !T.shotTouch && std::getenv("UFG_TRAILER_STANDING_SHOT") &&
               player->GetFloatVelocity() > 1.0f) {
      // Desktop check of the motion-captured shots from standing (tools/mocap/cmu_kicks.py):
      // stop on the ball first, so the engine picks a shot clip for a standing player.
      move(ballPos + TrailerFlat(at - ballPos).GetNormalized(Vector3(-a, 0, 0)) * .35f, idleVelocity,
           T.corner);
    } else if (T.phase == 2 && !T.shotTouch) {
      PlayerCommand command;
      command.desiredFunctionType = e_FunctionType_Shot;
      command.useDesiredMovement = false;
      command.useDesiredLookAt = false;
      command.desiredVelocityFloat = player->GetFloatVelocity();
      command.touchInfo.desiredDirection = TrailerFlat(T.corner - ballPos).GetNormalized(Vector3(a, 0, 0));
      command.touchInfo.autoDirectionBias = 1.f;
      command.touchInfo.desiredPower = 1.f;
      commandQueue.push_back(command);
      move(ballPos + TrailerFlat(T.corner - ballPos).GetNormalized(Vector3(a, 0, 0)) * .3f,
           dribbleVelocity, T.corner);  // settle onto the ball for the strike
    } else {
      move(at + Vector3(a * 3.f, 0, 0), dribbleVelocity, ballPos);
    }
    return true;
  }
  if (player == T.defender) {
    const Vector3 at = player->GetPosition();
    if (T.phase == 0) {
      // Jockey: close Ronaldo down, square on, eyes on the ball - never into his body.
      const Vector3 r = T.ronaldo->GetPosition();
      move(r + Vector3(a * 3.8f, 0, 0), dribbleVelocity, ballPos);
    } else if (T.phase == 1 && actualTime_ms - T.cutTime < 650) {
      // Bought the dummy: lunges to the outside, away from the ball's new line.
      const Vector3 wrong = at + Vector3(-a * .6f, T.cutFrom.coords[1] < 0 ? -2.6f : 2.6f, 0);
      move(wrong, sprintVelocity, wrong);
    } else if (T.phase == 1 && actualTime_ms - T.cutTime < 1300) {
      move(at, idleVelocity, T.ronaldo->GetPosition());  // off balance, turning
    } else {
      // Turns and chases, too late: he stays a few metres behind, on the touchline side.
      const Vector3 r = T.ronaldo->GetPosition();
      const Vector3 trail = r + Vector3(-a * 3.2f, T.cutFrom.coords[1] < 0 ? -2.6f : 2.6f, 0);
      move(trail, dribbleVelocity, ballPos);
    }
    return true;
  }
  auto found = T.targets.find(player->GetID());
  if (found == T.targets.end())
    return false;
  move(found->second.first, found->second.second, ballPos);
  return true;
}

namespace {
void TrailerLook(const Vector3& eye, const Vector3& focus, Quaternion& orientation,
                 Quaternion& nodeOrientation) {
  const Vector3 delta = focus - eye;
  const float horizontal = std::hypot(delta.coords[0], delta.coords[1]);
  orientation.SetAngleAxis(std::atan2(horizontal, eye.coords[2] - focus.coords[2]), Vector3(1, 0, 0));
  nodeOrientation.SetAngleAxis(delta.GetAngle2D() + 1.5f * pi, Vector3(0, 0, 1));
}
}  // namespace

bool Match::TrailerCamera() {
  auto& T = trailer;
  if (!T.active)
    return false;
  const unsigned long t = actualTime_ms;
  Shot shot;
  bool smooth = false;
  int shotId = 0;
  if (T.stage == 0) {
    if (t < StadiumEnd) {
      shot = StadiumShot(std::max<unsigned long>(t, TitleEnd));
      shotId = 1;
    } else {
      const float walk = float(t - WalkStart) * .001f;
      if (walk < 6.2f) {
        shot = WalkFrontShot(walk);
        shotId = 2;
      } else if (walk < 11.f) {
        shot = WalkSideShot(walk, walk - 6.2f);
        shotId = 3;
      } else {
        shot = WalkCraneShot(walk, walk - 11.f);
        shotId = 4;
      }
    }
  } else if (T.stage == 1) {
    shot.eye = Vector3(0, -40, 20);
    shot.focus = Vector3(0, 0, 0);
    shot.fov = 40;
    shotId = 5;
  } else if (T.stage == 2 && T.ronaldo) {
    const float a = T.attack;
    const Vector3 r = T.ronaldo->GetPosition(), b = ball->Predict(0);
    const float side = r.coords[1] < 0 ? -1.f : 1.f;
    if (T.phase <= 1) {
      // Low tracking shot from the touchline side, slightly ahead of the run.
      shot.eye = r + Vector3(a * 3.5f, side * 9.5f, 1.9f);
      shot.focus = r + Vector3(a * 2.5f, 0, .95f);
      shot.fov = 36;
      smooth = true;
      shotId = 6;
    } else if (T.phase == 2) {
      // The strike: very low and close, beside the ball, looking along the shot.
      const Vector3 dir = TrailerFlat(T.corner - b).GetNormalized(Vector3(a, 0, 0));
      const Vector3 right(-dir.coords[1], dir.coords[0], 0);
      const Vector3 base = T.shotTouch ? T.cutFrom : r;  // cutFrom is unused after the cut
      (void)base;
      // Film from the side away from the beaten defender, so he never blocks the strike.
      float away = side;
      if (T.defender)
        away = (T.defender->GetPosition() - r).GetDotProduct(right) > 0 ? -1.f : 1.f;
      // ...and from the side whose lens line is clear of every other body.
      auto blocked = [&](float s) {
        const Vector3 eye = r - dir * 3.2f + right * (s * 2.5f);
        for (int t = 0; t < 2; t++) {
          std::vector<Player*> all;
          teams[t]->GetActivePlayers(all);
          for (auto* p : all) {
            if (p == T.ronaldo)
              continue;
            const Vector3 q = p->GetPosition();
            const Vector3 line = TrailerFlat(r - eye);
            const float k = std::clamp((q - eye).GetDotProduct(line) / std::max(.01f, line.GetDotProduct(line)), 0.f, 1.f);
            if (TrailerDistance2D(q, eye + line * k) < 1.1f)
              return true;
          }
        }
        return false;
      };
      if (blocked(away) && !blocked(-away))
        away = -away;
      shot.eye = r - dir * 3.2f + right * (away * 2.5f) + Vector3(0, 0, .62f);
      shot.focus = r + dir * 1.2f + Vector3(0, 0, .55f);
      shot.fov = 30;
      smooth = true;
      shotId = 7;
    } else if (T.phase == 3) {
      // Flight: chase the ball from behind.
      const Vector3 v = ball->GetMovement();
      const Vector3 dir = v.GetLength() > 1.f ? v.GetNormalized() : Vector3(a, 0, 0);
      shot.eye = b - TrailerFlat(dir).GetNormalized(Vector3(a, 0, 0)) * 5.5f + Vector3(0, 0, .7f);
      shot.focus = b + dir * 8.f;
      shot.fov = 42;
      shotId = 8;  // locked to the ball: no lag behind a 30 m/s shot
    } else {
      // The dive, from behind the net: the keeper stretching, the ball beating his glove.
      shot.eye = Vector3(a * (pitchHalfW + 4.2f), T.corner.coords[1] * -.30f, 1.5f);
      shot.focus = Vector3(a * (pitchHalfW - 3.f), T.corner.coords[1] * .50f, 1.65f);
      shot.fov = 34;
      shotId = 9;
    }
  } else if (T.stage >= 3 && (!IsGoalScored() || goalScoredTimer < 600)) {
    // First moments of the goal: stay behind the net.
    shot.eye = Vector3(T.attack * (pitchHalfW + 4.6f), T.corner.coords[1] * -.35f, 1.55f);
    shot.focus = Vector3(T.attack * (pitchHalfW - 3.f), T.corner.coords[1] * .55f, 1.6f);
    shot.fov = 40;
    shotId = 9;
  } else {
    return false;  // the native goal celebration camera
  }
  if (shotId != T.lastShot) {
    T.lastShot = shotId;
    T.camValid = false;  // hard cut between shots
  }
  if (!T.camValid || !smooth) {
    T.camEye = shot.eye;
    T.camFocus = shot.focus;
    T.camFov = shot.fov;
    T.camValid = true;
  } else {
    T.camEye = T.camEye * .86f + shot.eye * .14f;
    T.camFocus = T.camFocus * .80f + shot.focus * .20f;
    T.camFov = T.camFov * .9f + shot.fov * .1f;
  }
  TrailerLook(T.camEye, T.camFocus, cameraOrientation, cameraNodeOrientation);
  cameraNodePosition = T.camEye;
  cameraFOV = T.camFov;
  cameraNearCap = .3f;
  cameraFarCap = 260.f;
  return true;
}

void Match::PutTrailerWalkout(unsigned long putTime_ms) {
#ifdef __ANDROID__
  auto& T = trailer;
  // From the stadium shot on: the teams wait in two columns at the touchline, then walk.
  const bool walking = T.active && T.stage == 0 && putTime_ms + 300 >= TitleEnd && putTime_ms < WalkEnd + 300;
  if (!walking && !trailerWalkRendered)
    return;
  const unsigned long base = WalkStart - 300;
  const unsigned long render = walking ? std::max(putTime_ms, base) : 0;
  for (int side = 0; side < 2; side++) {
    std::vector<Player*> players;
    teams[side]->GetActivePlayers(players);
    // Captain-style order: goalkeeper second, then by formation line.
    std::stable_sort(players.begin(), players.end(), [](Player* x, Player* y) {
      auto rank = [](Player* p) {
        const int r = int(p->GetFormationEntry().role);
        return r == e_PlayerRole_GK ? 1 : (r == e_PlayerRole_CB ? 0 : 2 + r);
      };
      return rank(x) < rank(y);
    });
    for (size_t i = 0; i < players.size(); i++)
      players[i]->PutMobileBreakPresentation(walking ? 3 : 0, render, side * 16 + int(i));
  }
  std::vector<PlayerBase*> crew;
  GetOfficialPlayers(crew);
  for (size_t i = 0; i < crew.size(); i++)
    crew[i]->PutMobileBreakPresentation(walking ? 3 : 0, render, 32 + int(i));
  trailerWalkRendered = walking;
#else
  (void)putTime_ms;
#endif
}
