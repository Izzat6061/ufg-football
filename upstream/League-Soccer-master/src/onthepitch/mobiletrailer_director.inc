// UFG_MODIFIED_NOTICE: UFG Football 2027 cinematic trailer director, 2026-12-22.
// Included once at the end of match.cpp. 2027.56: the film of Uzbekistan - Spain. The opening
// (stage 0) and what follows the goal (stage 3) are drawn over the match, nothing in it is
// changed; the attack (stage 2) is played by the engine: the director gives the players their
// commands and, at every kick, works out the speed of the ball that brings it to the next man.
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
void TrailerLook(const Vector3& eye, const Vector3& focus, Quaternion& orientation,
                 Quaternion& nodeOrientation) {
  const Vector3 delta = focus - eye;
  const float horizontal = std::hypot(delta.coords[0], delta.coords[1]);
  orientation.SetAngleAxis(std::atan2(horizontal, eye.coords[2] - focus.coords[2]), Vector3(1, 0, 0));
  nodeOrientation.SetAngleAxis(delta.GetAngle2D() + 1.5f * pi, Vector3(0, 0, 1));
}
// How the goal is celebrated in the film (mobilegoalcelebration.hpp).
constexpr unsigned long StrikeFollow = 130;  // ms after the contact the lens stays with the shooter
constexpr float TrailerStep = .22f;  // how far across the keeper gets before he dives (1: the corner)
constexpr int TrailerJoy = ufg::GenericGoalStyleFirst, TrailerJump = ufg::GenericGoalStyleFirst + 2;
}  // namespace

// The stars of the home side, however the database looks: a missing one is played by a team mate.
void Match::CastTrailer() {
  auto& T = trailer;
  std::vector<Player*> own;
  teams[0]->GetActivePlayers(own);
  std::fill(std::begin(T.star), std::end(T.star), nullptr);
  for (auto* p : own) {
    const int star = p->GetPlayerData() ? StarOf(p->GetPlayerData()->GetDatabaseID()) : -1;
    if (star >= 0 && !T.star[star])
      T.star[star] = p;
  }
  // The most attacking men first: the last star in the list is the scorer.
  std::stable_sort(own.begin(), own.end(), [](Player* x, Player* y) {
    return AI_GetMindSet(x->GetFormationEntry().role) > AI_GetMindSet(y->GetFormationEntry().role);
  });
  for (int star = StarCount - 1; star >= 0; star--) {
    if (T.star[star])
      continue;
    for (auto* p : own)
      if (p->GetFormationEntry().role != e_PlayerRole_GK &&
          std::find(std::begin(T.star), std::end(T.star), p) == std::end(T.star)) {
        T.star[star] = p;
        break;
      }
  }
  // The order of the walk-out.
  for (int side = 0; side < 2; side++) {
    std::vector<Player*> players;
    teams[side]->GetActivePlayers(players);
    std::stable_sort(players.begin(), players.end(), [](Player* x, Player* y) {
      auto rank = [](Player* p) {
        const int r = int(p->GetFormationEntry().role);
        return r == e_PlayerRole_CB ? 0 : r == e_PlayerRole_GK ? 1 : 2 + r;
      };
      return rank(x) < rank(y);
    });
    std::vector<Player*> column(players.size(), nullptr);
    if (side == 0)
      for (int star = 0; star < StarCount; star++)
        if (T.star[star] && size_t(WalkOrder(star)) < column.size())
          column[WalkOrder(star)] = T.star[star];
    size_t free = 0;
    for (auto* p : players) {
      if (std::find(column.begin(), column.end(), p) != column.end())
        continue;
      while (free < column.size() && column[free])
        free++;
      if (free < column.size())
        column[free] = p;
    }
    T.column[side] = column;
  }
}

std::string Match::TrailerName() const {
  const int star = trailer.card - 10;
  if (star < 0 || star >= StarCount || !trailer.star[star])
    return "";
  return trailer.star[star]->GetPlayerData()->GetLastName();
}

// Seconds until he is at `place`, at full speed and with the strides it takes to reach it.
static float TrailerArrival(Player* p, const Vector3& place) {
  constexpr float top = 7.5f;
  return TrailerDistance2D(p->GetPosition(), place) / top +
         std::max(0.f, top - p->GetFloatVelocity()) * .06f;
}

void Match::StartTrailerAttack() {
  auto& T = trailer;
  ufg::crash::Notef("trailer: attack setup at %lu ms", actualTime_ms);  // 2027.27
  T.stage = 2;
  T.leg = 0;
  T.phase = 0;
  T.attackStart = T.phaseStart = actualTime_ms;
  T.kickAt = T.arriveAt = T.shotTouch = T.diveAt = 0;
  T.base.clear();
  T.lastShot = -1;
  EnvironmentManager::GetInstance().SetGameTimeScale(1.f);
  CastTrailer();
  for (Player* p : T.star)
    if (!p) {
      T.finished = true;
      return;
    }
  const float a = -teams[0]->GetSide();
  T.attack = a;
  auto P = [a](float x, float y) { return Vector3(a * x, a * y, 0); };
  const Vector3 goal = P(55.f, 0);
  T.corner = TopCorner(a, a * Legs[LegCount - 1].meet.y);

  std::vector<Player*> own, opp;
  teams[0]->GetActivePlayers(own);
  teams[1]->GetActivePlayers(opp);
  SetBallRetainer(nullptr);
  mentalImages.clear();
  // The rest of the side keeps its shape behind the move; one runner on the far side.
  const Vector3 others[] = {P(24.f, 17.f),  P(-2.f, -9.f),   P(-17.f, -5.f),
                            P(-19.f, 8.f),  P(-9.f, -23.f),  P(-10.f, 24.f)};
  size_t slot = 0;
  for (int star = 0; star < StarCount; star++)
    T.star[star]->ResetPosition(P(Starts[star].x, Starts[star].y), P(30.f, Starts[star].y * .5f));
  for (auto* p : own) {
    if (std::find(std::begin(T.star), std::end(T.star), p) != std::end(T.star))
      continue;
    if (p->GetFormationEntry().role == e_PlayerRole_GK) {
      p->ResetPosition(P(-47.5f, 0.f), goal);
      continue;
    }
    const Vector3 at = others[std::min(slot++, std::size(others) - 1)];
    p->ResetPosition(at, goal);
    T.base[p->GetID()] = at;
  }
  // Spain: a back four on the edge of the box, two banks in front of it.
  const Vector3 block[] = {P(40.f, 4.5f),  P(39.5f, -5.f), P(38.f, 15.f),  P(38.f, -16.f),
                           P(30.f, 6.f),   P(23.f, -4.5f), P(12.f, 14.f),  P(20.f, 15.f),
                           P(3.f, 7.5f),   P(2.f, -5.f)};
  std::vector<Player*> backs;
  for (auto* p : opp) {
    if (p->GetFormationEntry().role != e_PlayerRole_GK) {
      backs.push_back(p);
      continue;
    }
    p->ResetPosition(P(53.6f, 0.f), P(0, 0));
    T.keeper = p;
  }
  std::stable_sort(backs.begin(), backs.end(), [](Player* x, Player* y) {
    return TrailerDefensiveRank(x->GetFormationEntry().role) <
           TrailerDefensiveRank(y->GetFormationEntry().role);
  });
  slot = 0;
  for (auto* p : backs) {
    const Vector3 at = block[std::min(slot++, std::size(block) - 1)];
    p->ResetPosition(at, P(0, 5.f));
    T.base[p->GetID()] = at;
  }
  const Vector3 first = P(Starts[0].x + .7f, Starts[0].y);
  ball->SetPosition(first + Vector3(0, 0, .11f));
  ball->SetMomentum(P(2.2f, 0));
  designatedPossessionPlayer = T.star[0];
  SDL_Log("[trailer] attack at %lu ms: %s > %s > %s > %s > %s", actualTime_ms,
          T.star[0]->GetPlayerData()->GetLastName().c_str(),
          T.star[1]->GetPlayerData()->GetLastName().c_str(),
          T.star[2]->GetPlayerData()->GetLastName().c_str(),
          T.star[3]->GetPlayerData()->GetLastName().c_str(),
          T.star[4]->GetPlayerData()->GetLastName().c_str());
}

// The speed of the ball that brings it along the grass to `target` in `seconds`, found with the
// ball's own prediction (drag, friction, spin), so nothing has to be steered on the way.
void Match::SendTrailerBall(const Vector3& target, float seconds) {
  const Vector3 from = ball->Predict(0);
  const unsigned ms = unsigned(std::clamp(seconds, .15f, 2.8f) * 100.f) * 10;
  Vector3 m = TrailerFlat(target - from) * (1.12f / seconds) + Vector3(0, 0, .5f);
  ball->SetRotation(0, 0, 0);
  for (int i = 0; i < 8; i++) {
    ball->SetMomentum(m);
    m += TrailerFlat(target - ball->Predict(ms)) * (.9f / seconds);
  }
  ball->SetMomentum(m);
}

// The shot: `speed` m/s towards the corner, bent until it crosses the goal line in it.
void Match::AimTrailerShot(float speed) {
  auto& T = trailer;
  const float a = T.attack, goalX = a * pitchHalfW;
  const Vector3 b = ball->Predict(0);
  const Vector3 aim = TrailerFlat(T.corner - b).GetNormalized(Vector3(a, 0, 0));
  Vector3 m = aim * speed + Vector3(0, 0, speed * .08f);
  ball->SetRotation(0, 0, -a * 16.f);  // a bend to the outside, no loop
  for (int iteration = 0; iteration < 12; iteration++) {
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
  if (T.stage <= 1) {
    if (!T.star[0]) {
      CastTrailer();
      SDL_Log("[trailer] opening at %lu ms", t);
    }
    T.music = 1;
    T.black = PresentationBlack(t);
    T.card = CardAt(t, T.cardAlpha);
    // The parts of the opening are joined by a short dip of the picture.
    for (unsigned long cut : {StadiumEnd, HomeFansEnd, AwayFansEnd, BannerEnd})
      if (t + 130 >= cut && T.cutDone < cut) {
        T.cutDone = cut;
#ifdef __ANDROID__
        ufg::SoftCut(130, cut == HomeFansEnd ? 90 : 190);
#endif
      }
    if (T.stage == 0 && !IsMobilePreMatchPresentationActive())
      T.stage = 1;
  }
  if (T.stage == 1 && t >= LineEnd && IsInPlay() && !IsInSetPiece() &&
      matchPhase == e_MatchPhase_1stHalf && !IsGoalScored())
    StartTrailerAttack();
  if (T.stage == 2)
    PlayTrailerAttack();
  if (T.stage == 3) {
    const unsigned long g = t - T.goalAt;
    const float a = T.attack;
    T.black = 0.f;
    T.card = 0;
    clock.SetGameTimeScale(g < NetShotEnd ? .26f : 1.f);
    if (g >= FansShotEnd && !T.scene.ready) {
      // The four who made the goal, in front of the camera, then all five at the corner.
      BuildTrailerScene(3, TrailerJoy);
      T.scene.landing = Vector3(a * 27.f, a * -4.f, 0);
      T.scene.run = Vector3(a * -.35f, 1.f, 0).GetNormalized();
      T.sceneStart = t;
      T.sceneFrom = ufg::GoalStyleStart(TrailerJoy);
    }
    if (g >= TeamShotEnd && T.scene.actors[0].clip == TrailerJoy) {
      BuildTrailerScene(Ronaldo, TrailerJump);
      T.scene.landing = CelebrationSpot();
      T.scene.run = CelebrationRun();
      T.scene.actors[0].position = T.scene.landing;
      T.sceneStart = t;
      T.sceneFrom = ufg::GoalStart;
    }
    if (T.scene.ready)
      T.sceneTime = T.sceneFrom + (t - T.sceneStart);
    // The five together: the last picture of the film takes its time.
    if (T.scene.ready && T.scene.actors[0].clip == TrailerJump && ufg::GoalShot(T.sceneTime, TrailerJump) == 4)
      clock.SetGameTimeScale(.48f);
    if (T.scene.ready && T.scene.actors[0].clip == TrailerJump &&
        T.sceneTime + 600 >= ufg::GoalStyleWipe(TrailerJump)) {
      T.stage = 4;
      T.endStart = t;
    }
  }
  if (T.stage == 4) {
    clock.SetGameTimeScale(1.f);
    const float e = float(t - T.endStart);
    if (T.scene.ready)
      T.sceneTime = std::min(T.sceneFrom + (t - T.sceneStart), ufg::GoalStyleWipe(TrailerJump) - 20);
    T.black = Smooth(e / 900.f);
    T.card = 2;
    T.cardAlpha = Smooth((e - 900.f) / 900.f) * (1.f - Smooth((e - float(EndCard) + 900.f) / 800.f));
    if (t - T.endStart >= EndCard) {
      T.finished = true;
      T.music = 0;
      clock.SetGameTimeScale(1.f);
    }
  }
}

// The celebration of `hero` with the other makers of the goal around him.
void Match::BuildTrailerScene(int hero, int style) {
  auto& T = trailer;
  auto actor = [&](Player* p) {
    return ufg::GoalActor{p->GetID(), 0, false, p->GetPosition(), p->GetPlayerData()->GetHeight(), style};
  };
  T.scene = ufg::BuildGoalScene(hero == Ronaldo ? 300 : 100, 0, T.star[hero]->GetID(),
                                teams[0]->GetSide(), {actor(T.star[hero])}, pitchHalfW, pitchHalfH);
  T.scene.film = true;
  int place = 1;
  for (int star : {int(Messi), int(Neymar), int(Abdujabborov), int(Farrukh)})
    if (star != hero && place < ufg::GoalActorCount)
      T.scene.actors[place++] = actor(T.star[star]);
}

void Match::PlayTrailerAttack() {
  auto& T = trailer;
  const unsigned long t = actualTime_ms, since = t - T.phaseStart;
  const float a = T.attack;
  auto& clock = EnvironmentManager::GetInstance();
  T.card = 0;
  T.black = 1.f - Smooth((float(t) - float(T.attackStart) - 60.f) / 500.f);
  T.music = T.shotTouch ? 3 : 2;
  const Vector3 b = ball->Predict(0);
  float target = 1.f;
  auto next = [&](int phase) {
    T.phase = phase;
    T.phaseStart = t;
  };
  if (T.leg < LegCount) {
    const Leg& leg = Legs[T.leg];
    Player* from = T.star[leg.from];
    Player* to = T.star[leg.to];
    const Vector3 meet(a * leg.meet.x, a * leg.meet.y, .11f);
    const float seconds = std::max(.35f, TrailerDistance2D(b, meet) / leg.speed);
    if (T.phase == 0) {  // he has it
      KeepTrailerBall(from);
      if (leg.from == Neymar && since > 420 && since < 950)
        target = .40f;  // he lifts his head ...
      else if (leg.from == Neymar && since >= 950)
        target = .75f;  // ... Messi is running
      else if (leg.from == Messi && since > 300 && since < 620)
        target = .45f;  // he has seen Ronaldo
      else if (leg.from == Messi && since >= 620)
        target = .60f;
      // The last pass waits for the run of the shooter.
      const bool ready = T.leg < LegCount - 1 || since > (unsigned long)leg.hold_ms + 1300 ||
                         TrailerArrival(to, meet) < seconds + .25f;
      if (since >= (unsigned long)leg.hold_ms && ready && TrailerDistance2D(from->GetPosition(), b) < 1.5f)
        next(1);
    } else if (T.phase == 1) {  // he plays it
      const bool struck = from->GetLastTouchTime_ms() > T.phaseStart &&
                          from->GetCurrentFunctionType() == e_FunctionType_ShortPass;
      if (!struck)
        KeepTrailerBall(from, .8f);
      if (struck || since > 750) {
        if (!struck) {
          SDL_Log("[trailer] leg %d: no kick clip, the ball goes anyway", T.leg);
          from->GetTeam()->SetLastTouchPlayer(from, e_TouchType_Intentional_Kicked);
        }
        // Played into the run: the ball and the man are there at the same moment.
        const float run = TrailerArrival(to, meet);
        const float flight = T.leg == LegCount - 1 ? std::clamp(run, .75f, 2.0f)
                                                   : std::clamp(run, seconds, seconds + .5f);
        SendTrailerBall(meet, flight);
        T.kickAt = t;
        T.arriveAt = t + (unsigned long)(flight * 1000.f);
        SDL_Log("[trailer] +%lu leg %d: %s plays it %.1f m in %.2f s (the run %.2f s)", t - T.attackStart,
                T.leg, from->GetPlayerData()->GetLastName().c_str(), TrailerDistance2D(b, meet), flight, run);
        next(2);
      }
    } else {  // it is on its way
      const bool last = T.leg == LegCount - 1;
      const bool shot = last && to->GetCurrentFunctionType() == e_FunctionType_Shot;
      if (last && shot)
        target = .20f;
      else if (last && t + 420 > T.arriveAt)
        target = .50f;  // the last strides before the strike
      const bool touched = to->GetLastTouchTime_ms() > T.kickAt;
      if (last && touched && shot) {
        T.shotTouch = t;
      } else if (!last && touched) {
        T.leg++;
        next(0);
        SDL_Log("[trailer] +%lu %s has it", t - T.attackStart, to->GetPlayerData()->GetLastName().c_str());
      } else if (!last && t > T.arriveAt + 160) {
        KeepTrailerBall(to);
        if (t > T.arriveAt + 520) {
          SDL_Log("[trailer] +%lu leg %d: taken without a touch", t - T.attackStart, T.leg);
          to->GetTeam()->SetLastTouchPlayer(to, e_TouchType_Intentional_Nonkicked);
          T.leg++;
          next(0);
        }
      } else if (last && t > T.arriveAt + 200 && !shot) {
        KeepTrailerBall(to);
        if (t > T.arriveAt + 1600) {
          SDL_Log("[trailer] no shot clip, the ball goes anyway");
          to->GetTeam()->SetLastTouchPlayer(to, e_TouchType_Intentional_Kicked);
          T.shotTouch = t;
        }
      }
      if (T.shotTouch) {
        AimTrailerShot(37.f);
        SetKeeperBeatenShot(to->GetLastTouchTime_ms());  // he dives, the glove misses
#ifdef __ANDROID__
        ufg::cannonStruck.store(t * .001f);  // the white streak behind the ball
#endif
        SDL_Log("[trailer] +%lu shot from %.1f m, %.0f km/h", t - T.attackStart,
                TrailerDistance2D(b, T.corner), ball->GetMovement().GetLength() * 3.6f);
        T.leg = LegCount;
        next(0);
      }
    }
  } else {
    const float goalX = a * pitchHalfW, left = std::fabs(b.coords[0] - goalX);
    if (T.phase == 0) {  // the contact, still slow, then the flight
      target = since < StrikeFollow ? .20f : .42f;
      if (left < 11.f)
        next(1);
    } else {
      target = .17f;  // the dive
    }
    if ((t / 10) % 8 == 0 && b.coords[0] * a < pitchHalfW - 1.f) {
      // Gentle correction during the flight (the keeper's dive never decides it).
      Vector3 m = ball->GetMovement();
      Vector3 previous = b;
      for (int ms = 10; ms < int(ballPredictionSize_ms); ms += 10) {
        const Vector3 then = ball->Predict(ms);
        if ((previous.coords[0] - goalX) * (then.coords[0] - goalX) <= 0 &&
            std::fabs(then.coords[0] - previous.coords[0]) > 1e-5f) {
          const float k = (goalX - previous.coords[0]) / (then.coords[0] - previous.coords[0]);
          const Vector3 at = previous * (1 - k) + then * k;
          const float seconds = std::max(.05f, (ms - 10 + k * 10) * .001f);
          m.coords[1] += (T.corner.coords[1] - at.coords[1]) / seconds * .8f;
          m.coords[2] += (T.corner.coords[2] - at.coords[2]) / seconds * .8f;
          ball->SetMomentum(m);
          break;
        }
        previous = then;
      }
    }
    if (!T.diveAt && T.keeper && T.keeper->GetCurrentFunctionType() == e_FunctionType_Deflect)
      T.diveAt = t;
    if (IsGoalScored()) {
      T.stage = 3;
      T.goalAt = t;
      T.scene = ufg::GoalScene();
      T.sceneTime = 0;
      ufg::crash::Notef("trailer: goal at %lu ms", t);
      SDL_Log("[trailer] +%lu goal: ball (%.2f, %.2f, %.2f)", t - T.attackStart, b.coords[0],
              b.coords[1], b.coords[2]);
      return;
    }
  }
  if (t - T.attackStart > 20000) {  // never hang in the film: behind black, from the beginning
    SDL_Log("[trailer] attack stalled, restarting");
    StartTrailerAttack();
    return;
  }
  static const bool debug = std::getenv("UFG_TRAILER_DEBUG") != nullptr;
  if (debug && (t / 10) % 15 == 0) {
    Player* p = T.star[std::min(T.leg, LegCount - 1) + (T.phase == 2 || T.leg == LegCount ? 1 : 0)];
    SDL_Log("[trailer-debug] +%lu leg%d ph%d ball(%.1f,%.1f,%.1f) v%.1f %s(%.1f,%.1f) v%.1f f%d R(%.1f,%.1f) v%.1f K(%.1f,%.1f) f%d %s",
            t - T.attackStart, T.leg, T.phase, b.coords[0], b.coords[1], b.coords[2],
            ball->GetMovement().GetLength(), p->GetPlayerData()->GetLastName().c_str(),
            p->GetPosition().coords[0], p->GetPosition().coords[1], p->GetFloatVelocity(),
            int(p->GetCurrentFunctionType()), T.star[Ronaldo]->GetPosition().coords[0],
            T.star[Ronaldo]->GetPosition().coords[1], T.star[Ronaldo]->GetFloatVelocity(),
            T.keeper ? T.keeper->GetPosition().coords[0] : 0.f,
            T.keeper ? T.keeper->GetPosition().coords[1] : 0.f,
            T.keeper ? int(T.keeper->GetCurrentFunctionType()) : -1,
            T.keeper && T.shotTouch && T.keeper->GetCurrentAnim()->anim
                ? T.keeper->GetCurrentAnim()->anim->GetName().c_str() : "");
  }
  // "Slow, then sharply fast": slowing eases in over a few ticks, speeding up is instant.
  const float current = clock.GetGameTimeScale();
  clock.SetGameTimeScale(target >= current ? target : current + (target - current) * .45f);
}

// A ball that has got away from the man who should have it comes back to his feet by itself: a
// push of a few m/s along the grass, only when no touch of his own is about to do it.
void Match::KeepTrailerBall(Player* p, float reach) {
  const Vector3 b = ball->Predict(0);
  const Vector3 feet = p->GetPosition() + p->GetMovement() * .12f + p->GetDirectionVec() * .45f;
  const Vector3 away = TrailerFlat(feet - b);
  if (away.GetLength() < reach || p->GetLastTouchTime_ms() + 150 > actualTime_ms)
    return;
  const Vector3 m = p->GetMovement() + away * 3.2f;
  ball->SetMomentum(m * (std::min(m.GetLength(), 11.f) / std::max(.1f, m.GetLength())));
}

// Where a man of the shape goes now: with the ball, but off the line it is played along.
Vector3 Match::TrailerPlace(Player* p, const Vector3& base, bool opponent) {
  auto& T = trailer;
  const float a = T.attack;
  const Vector3 b = ball->Predict(0).Get2D();
  Vector3 to = base;
  const float forward = std::clamp((b.coords[0] * a + 12.f) / 40.f, 0.f, 1.f);
  if (opponent) {
    to.coords[1] += (b.coords[1] - base.coords[1]) * .22f;
    to.coords[0] += a * (base.coords[0] * a > 33.f ? 3.f : 8.f) * forward;
  } else {
    to.coords[1] += (b.coords[1] - base.coords[1]) * .08f;
    to.coords[0] += a * 15.f * forward;
  }
  const int leg = std::min(T.leg, LegCount - 1);
  Player* holder = T.star[T.leg == LegCount || T.phase == 2 ? Legs[leg].to : Legs[leg].from];
  // The two nearest opponents close him down and stay a stride away: they come too late.
  if (opponent) {
    int nearer = 0;
    const float mine = TrailerDistance2D(p->GetPosition(), holder->GetPosition());
    for (const auto& entry : T.base) {
      Player* other = GetPlayer(entry.first);
      if (other && other != p && other->GetTeamID() == p->GetTeamID() &&
          TrailerDistance2D(other->GetPosition(), holder->GetPosition()) < mine)
        nearer++;
    }
    if (nearer < 2 && mine < 19.f) {
      const Vector3 goalwards = (Vector3(a * 55.f, 0, 0) - holder->GetPosition()).Get2D().GetNormalized();
      to = holder->GetPosition() + holder->GetMovement() * .25f +
           goalwards.GetRotated2D(nearer ? .9f : -.25f) *
               ((nearer ? 3.6f : 2.9f) + (T.leg >= LegCount - 1 && holder == T.star[Ronaldo] ? 2.2f : 0.f));
    }
  }
  // The lane of this pass (or of the shot) stays free.
  const Vector3 end = T.leg == LegCount || (leg == LegCount - 1 && T.phase == 2)
                          ? T.corner.Get2D()
                          : Vector3(a * Legs[leg].meet.x, a * Legs[leg].meet.y, 0);
  const Vector3 begin = T.leg == LegCount ? b : T.star[Legs[leg].from]->GetPosition().Get2D();
  auto clear = [&](const Vector3& from, const Vector3& until, float room) {
    const Vector3 line = until - from;
    const float length2 = std::max(.01f, line.GetDotProduct(line));
    const float k = std::clamp((to - from).GetDotProduct(line) / length2, 0.f, 1.f);
    const Vector3 off = to - (from + line * k);
    const float d = off.GetLength();
    if (d < room && k > .02f && k < .98f)
      to += (d > .05f ? off * (1.f / d) : line.GetNormalized().GetRotated2D(.5f * pi)) * (room - d);
  };
  clear(begin, end, 1.9f);
  if (T.leg >= LegCount - 2)  // the way of the shot is open before he takes it
    clear(Vector3(a * Legs[LegCount - 1].meet.x, a * Legs[LegCount - 1].meet.y, 0), T.corner.Get2D(), 2.3f);
  return to;
}

bool Match::TrailerCommand(Player* player, std::vector<PlayerCommand>& commandQueue) {
  auto& T = trailer;
  if (!T.active || T.stage != 2 || !IsInPlay() || IsInSetPiece() || IsGoalScored())
    return false;
  const float a = T.attack;
  const unsigned long now = actualTime_ms;
  const Vector3 b = ball->Predict(0), at = player->GetPosition();
  auto move = [&](const Vector3& to, float velocity, const Vector3& lookAt) {
    PlayerCommand command;
    command.desiredFunctionType = e_FunctionType_Movement;
    command.useDesiredMovement = true;
    const Vector3 d = TrailerFlat(to - at);
    if (d.GetLength() < .45f)
      velocity = idleVelocity;
    command.desiredDirection = velocity < idleDribbleSwitch
                                   ? TrailerFlat(lookAt - at).GetNormalized(player->GetDirectionVec())
                                   : d.GetNormalized(player->GetDirectionVec());
    command.desiredVelocityFloat = velocity;
    command.useDesiredLookAt = true;
    command.desiredLookAt = lookAt.Get2D();
    commandQueue.push_back(command);
  };
  // A touch of the ball in this direction, when it can be reached.
  auto touch = [&](e_FunctionType type, const Vector3& direction, float velocity) {
    PlayerCommand command;
    command.desiredFunctionType = type;
    command.useDesiredMovement = true;
    command.desiredDirection = TrailerFlat(direction).GetNormalized(player->GetDirectionVec());
    command.desiredVelocityFloat = velocity;
    command.useDesiredLookAt = true;
    command.desiredLookAt = at + command.desiredDirection * 10.f;
    commandQueue.push_back(command);
  };
  // In time for the ball: early enough, but not standing there long before it comes.
  auto pace = [&](const Vector3& to, unsigned long when) {
    const float left = std::max(.12f, (float(when) - float(now)) * .001f - .18f);
    return std::clamp(TrailerDistance2D(at, to) / left, 0.f, sprintVelocity);
  };
  if (player == T.keeper) {
    // He takes two steps across, then goes at full stretch: the engine picks the dive and its
    // moment, SetKeeperBeatenShot (at the strike) keeps his glove off the ball.
    if (T.shotTouch) {
      PlayerCommand command;
      command.desiredFunctionType = e_FunctionType_Deflect;
      command.useDesiredMovement = false;
      command.useDesiredLookAt = false;
      commandQueue.push_back(command);
      const bool seen = now - T.shotTouch > 260;
      move(Vector3(a * 53.7f, seen ? T.corner.coords[1] * TrailerStep : at.coords[1], 0),
           seen ? 3.4f : idleVelocity, b);
      return true;
    }
    // On his toes between the ball and the middle of the goal, never quite in the right place.
    const float y = std::clamp(b.coords[1] * .07f, -1.f, 1.f) * (T.leg == LegCount - 1 ? .4f : 1.f);
    move(Vector3(a * 53.4f, y, 0), dribbleVelocity, b);
    return true;
  }
  if (player->GetFormationEntry().role == e_PlayerRole_GK) {
    move(Vector3(a * -47.f, 0, 0), idleVelocity, b);
    return true;
  }
  int star = -1;
  for (int i = 0; i < StarCount; i++)
    if (T.star[i] == player)
      star = i;
  if (star < 0) {
    const auto found = T.base.find(player->GetID());
    if (found == T.base.end())
      return false;
    const Vector3 to = TrailerPlace(player, found->second, player->GetTeamID() != 0);
    move(to, std::clamp(TrailerDistance2D(at, to) * 1.1f, 0.f, sprintVelocity * .92f), b);
    return true;
  }
  const int leg = T.leg;
  if (leg < LegCount && star == Legs[leg].from && T.phase <= 1) {
    const Vector3 meet(a * Legs[leg].meet.x, a * Legs[leg].meet.y, 0);
    const Vector3 pass = (meet - at).Get2D().GetNormalized(Vector3(a, 0, 0));
    if (T.phase == 1) {
      PlayerCommand command;
      command.desiredFunctionType = e_FunctionType_ShortPass;
      command.useDesiredMovement = false;
      command.useDesiredLookAt = false;
      command.touchInfo.desiredDirection = pass;
      command.touchInfo.inputDirection = pass;
      command.touchInfo.desiredPower = .42f;
      command.touchInfo.inputPower = .42f;
      command.touchInfo.targetPlayer = command.touchInfo.forcedTargetPlayer = T.star[Legs[leg].to];
      commandQueue.push_back(command);
    }
    // With the ball at his feet: towards goal, opening up for the man he will find.
    const float open = star == Neymar ? .75f : star == Messi ? .62f : .30f;
    const Vector3 way = (Vector3(a, 0, 0) * (1.f - open) + pass * open).GetNormalized(Vector3(a, 0, 0));
    const float speed = star == Neymar && now - T.phaseStart > 350 ? 2.0f : star == Farrukh ? 4.4f : 3.4f;
    touch(e_FunctionType_BallControl, way, speed);
    // He looks up at the man who is running, not at the ball.
    const bool seeing = (star == Neymar || star == Messi) && now - T.phaseStart > 250;
    const Vector3 toBall = TrailerFlat(b - at);
    move(toBall.GetLength() > .8f ? b + way * .3f : at + way * 3.f, speed,
         seeing ? T.star[Legs[leg].to]->GetPosition() : at + way * 8.f);
    return true;
  }
  // The next man: he times his run to meet the ball.
  int own = -1;
  for (int i = 0; i < LegCount; i++)
    if (Legs[i].to == star)
      own = i;
  if (own >= 0 && leg <= own) {
    const Vector3 meet(a * Legs[own].meet.x, a * Legs[own].meet.y, 0);
    unsigned long when = now;  // when the ball will be there
    if (leg == own && T.phase == 2)
      when = T.arriveAt;
    else
      for (int i = leg; i <= own; i++) {
        const Vector3 from = i == leg ? b.Get2D() : Vector3(a * Legs[i - 1].meet.x, a * Legs[i - 1].meet.y, 0);
        const Vector3 to(a * Legs[i].meet.x, a * Legs[i].meet.y, 0);
        const long flight = long(TrailerDistance2D(from, to) / Legs[i].speed * 1000.f);
        const long gone = i == leg && T.phase <= 1 ? long(now - T.phaseStart) : 0;
        when += i == leg && T.phase == 2 ? T.arriveAt - now
                                         : std::max(0l, Legs[i].hold_ms + 250 - gone) + flight;
      }
    const bool shooter = own == LegCount - 1;
    // He shows himself at the last moment, at full speed (the shooter from thirty metres away).
    const float needed = pace(meet, when);
    const float sprint = TrailerDistance2D(at, meet) / 7.6f + .35f;
    const bool coming = leg == own && T.phase == 2;
    const bool wait = !coming && (shooter ? (float(when) - float(now)) * .001f > sprint : needed < 3.2f);
    if (leg == own && T.phase == 2) {
      const Vector3 onward = own + 1 < LegCount
                                 ? Vector3(a * Legs[own + 1].meet.x, a * Legs[own + 1].meet.y, 0) - at
                                 : T.corner - at;
      const long left = long(T.arriveAt) - long(now);
      if (shooter && left < 520) {
        PlayerCommand command;
        command.desiredFunctionType = e_FunctionType_Shot;
        command.useDesiredMovement = false;
        command.useDesiredLookAt = false;
        command.modifier = e_PlayerCommandModifier_PowerShot;
        command.desiredVelocityFloat = player->GetFloatVelocity();
        command.touchInfo.desiredDirection = TrailerFlat(T.corner - b).GetNormalized(Vector3(a, 0, 0));
        command.touchInfo.autoDirectionBias = 1.f;
        command.touchInfo.desiredPower = 1.f;
        commandQueue.push_back(command);
      }
      if (!shooter && left < 420) {
        touch(e_FunctionType_Trap, onward, 3.4f);
        touch(e_FunctionType_BallControl, onward, 3.4f);
      }
      const Vector3 there = left < 0 ? b : meet;
      move(there, std::max(needed, TrailerDistance2D(at, there) > .5f ? 2.f : 0.f), b);
    } else if (wait) {
      // Not yet: eyes on the ball.
      move(at + (meet - at) * .3f, shooter || own == 0 ? 1.6f : 0.f, b);
    } else {
      move(meet, shooter ? std::max(needed, 6.8f) : needed, TrailerDistance2D(at, meet) > 7.f ? at + (meet - at) * .5f + (b - at) * .2f : b);
    }
    return true;
  }
  // He has played his part: he follows the move.
  struct Behind { float back, y; };
  constexpr Behind places[StarCount] = {{15.f, 1.f}, {7.f, 17.f}, {8.f, 10.5f}, {3.f, -11.f}, {0, 0}};
  const Vector3 follow(a * std::min(b.coords[0] * a, 34.f) - a * places[star].back, a * places[star].y, 0);
  move(follow, std::clamp(TrailerDistance2D(at, follow) * .7f, 0.f, 6.2f), b);
  return true;
}

template <class State>
static Shot NetShotAt(const State& T, float k) {
  const float a = T.attack, y = T.corner.coords[1];
  Shot s;
  k = Smooth(k);
  s.eye = Vector3(a * (46.4f + .9f * k), y * -.08f, .72f);
  s.focus = Vector3(a * 55.2f, y * (.56f + .16f * k), 1.38f + .22f * k);
  s.fov = 37 - 7 * k;
  return s;
}

bool Match::TrailerCamera() {
  auto& T = trailer;
  if (!T.active)
    return false;
  const unsigned long t = actualTime_ms;
  const float seconds = t * .001f;
  Shot shot;
  bool smooth = false;
  int id = 0;
  if (T.stage <= 1) {
    if (t < StadiumEnd) {
      shot = StadiumShot(std::max<unsigned long>(t, TitleEnd));
      id = 1;
    } else if (t < HomeFansEnd) {
      const float k = float(t - StadiumEnd) / float(HomeFansEnd - StadiumEnd);
      shot = ShotOf(ufg::SampleFanShot(ufg::kDescent_ms + (unsigned long)(k * (ufg::kHomeFanShot_ms - 20))));
      id = 2;
    } else if (t < AwayFansEnd) {
      const float k = float(t - HomeFansEnd) / float(AwayFansEnd - HomeFansEnd);
      shot = ShotOf(ufg::SampleFanShot(ufg::kDescent_ms + ufg::kHomeFanShot_ms +
                                       (unsigned long)(k * (ufg::kFanShots_ms - ufg::kHomeFanShot_ms - 20))));
      id = 3;
    } else if (t < BannerEnd) {
      shot = ShotOf(ufg::SampleTifoShot(2.4f + float(t - AwayFansEnd) * .00095f));
      id = 4;
    } else {
      const unsigned long at = std::min<unsigned long>(t, WalkEnd - 1);
      const float walk = float(at - WalkStart) * .001f;
      if (at < WalkFrontEnd) {
        shot = WalkFrontShot(walk);
        id = 5;
      } else {
        const int star = int((at - WalkFrontEnd) / StarShot);
        const float into = float((at - WalkFrontEnd) % StarShot) * .001f;
        id = 10 + star;
        if (Player* p = T.star[star]) {
          const auto pose = WalkoutPose(0, WalkOrder(star), walk, unsigned(p->GetID()) * 2654435761u);
          shot = StarWalkShot(star, pose.position, p->GetPlayerData()->GetHeight(), into);
        }
      }
    }
  } else if (T.stage == 2 && T.star[Ronaldo]) {
    const float a = T.attack;
    const Vector3 b = ball->Predict(0);
    const unsigned long since = t - T.phaseStart;
    const auto body = [&](int star) { return T.star[star]->GetPosition(); };
    const auto tall = [&](int star) { return T.star[star]->GetPlayerData()->GetHeight(); };
    const Vector3 goalwards(a, 0, 0), across(0, a, 0);
    // The man who has the ball, or who gets it now.
    const int leg = std::min(T.leg, LegCount - 1);
    const Leg& l = Legs[leg];
    const Vector3 meet(a * l.meet.x, a * l.meet.y, 0);
    smooth = true;
    if (T.leg == 0 && T.phase < 2) {
      // Farrukh starts it: low, in front of him.
      shot.eye = body(Farrukh) + goalwards * 5.4f - across * 3.0f + Vector3(0, 0, .85f);
      shot.focus = body(Farrukh) + Vector3(0, 0, 1.0f) + across * .5f;
      shot.fov = 36;
      id = 20;
    } else if (T.leg == 0) {
      // With the ball to Abdujabborov on the wing.
      const Vector3 way = (meet - b).Get2D().GetLength() > 2.f ? (meet - b).Get2D().GetNormalized()
                                                               : T.camWay;
      T.camWay = way;
      shot.eye = b.Get2D() - way * 6.2f + Vector3(0, 0, 1.55f);
      shot.focus = b.Get2D() * .45f + body(Abdujabborov) * .55f + Vector3(0, 0, .9f);
      shot.fov = 42;
      id = 21;
    } else if (T.leg == 1) {
      // Abdujabborov: his face while he looks for Neymar; then from the touchline, the ball runs
      // away from the camera.
      if (T.phase < 2) {
        shot.eye = body(Abdujabborov) + goalwards * 3.6f - across * 3.4f + Vector3(0, 0, 1.2f);
        shot.focus = body(Abdujabborov) + Vector3(0, 0, 1.05f);
        shot.fov = 34;
        id = 33;
      } else {
        shot.eye = body(Abdujabborov) + across * 4.6f + goalwards * -1.8f +
                   Vector3(0, 0, 1.15f);
        shot.focus = b.Get2D() * .7f + body(Neymar) * .3f + Vector3(0, 0, .9f);
        shot.fov = 32;
        id = 22;
      }
    } else if (T.leg == 2 && T.phase == 0 && since < 950) {
      // Neymar: he takes it, lifts his head - the lens goes to his face.
      const Vector3 face = (body(Messi) - body(Neymar)).Get2D().GetNormalized(goalwards);
      const bool close = since > 420;
      shot.eye = body(Neymar) + face.GetRotated2D(a * (close ? .50f : .62f)) * (close ? 2.9f : 4.6f) +
                 Vector3(0, 0, close ? tall(Neymar) * .90f : 1.05f) + Hand(seconds * 2.f, .008f);
      shot.focus = body(Neymar) + Vector3(0, 0, close ? tall(Neymar) * .86f : 1.0f);
      shot.fov = close ? 25.f : 38.f;
      id = close ? 24 : 23;
    } else if (T.leg == 2 && T.phase == 0) {
      // Messi has seen it too: he goes into the space, the camera runs with him.
      const Vector3 way = T.star[Messi]->GetMovement().Get2D().GetNormalized(goalwards);
      shot.eye = body(Messi) + way * 5.2f + way.GetRotated2D(-a * .5f * pi) * 2.6f + Vector3(0, 0, 1.1f);
      shot.focus = body(Messi) + way * .3f + Vector3(0, 0, 1.12f);
      shot.fov = 30;
      id = 25;
    } else if (T.leg == 2) {
      // Over the shoulder of Neymar: the pass goes through, Messi meets it.
      const Vector3 way = (meet - body(Neymar)).Get2D().GetNormalized(goalwards);
      if (T.phase == 1)
        T.camWay = body(Neymar) - way * 3.6f + way.GetRotated2D(a * .5f * pi) * 1.5f;
      shot.eye = T.camWay + Vector3(0, 0, 1.95f) + way * (T.phase == 2 ? std::min(3.4f, since * .003f) : 0.f);
      shot.focus = (T.phase == 1 ? body(Neymar) * .4f + meet * .6f : b.Get2D() * .55f + meet * .45f) +
                   Vector3(0, 0, .8f);
      shot.fov = 40;
      id = 26;
    } else if (T.leg == 3 && T.phase == 0 && since < 620) {
      // Messi with the ball, his eyes on the run of Ronaldo.
      const Vector3 face = (body(Ronaldo) - body(Messi)).Get2D().GetNormalized(across);
      shot.eye = body(Messi) + face.GetRotated2D(-a * .55f) * 3.4f +
                 Vector3(0, 0, tall(Messi) * .86f) + Hand(seconds * 2.f, .008f);
      shot.focus = body(Messi) + Vector3(0, 0, tall(Messi) * .78f);
      shot.fov = 31;
      id = 27;
    } else if (T.leg == 3 && T.phase == 0) {
      // Ronaldo at full speed, from the front through a long lens.
      const Vector3 way = (meet - body(Ronaldo)).Get2D().GetNormalized(goalwards);
      shot.eye = body(Ronaldo) + way * 11.f + way.GetRotated2D(.5f * pi) * 1.4f + Vector3(0, 0, .8f);
      shot.focus = body(Ronaldo) + Vector3(0, 0, 1.02f);
      shot.fov = 15;
      id = 28;
    } else if (T.leg == 3 && T.star[Ronaldo]->GetCurrentFunctionType() != e_FunctionType_Shot &&
               (T.phase == 1 || t + 520 < T.arriveAt)) {
      // The lay-off: past the shoulder of Messi, Ronaldo comes straight at the lens.
      const Vector3 way = (meet - body(Messi)).Get2D().GetNormalized(across);
      if (T.phase == 1)
        T.camWay = body(Messi) - way * 3.2f + goalwards * 2.3f;
      shot.eye = T.camWay + Vector3(0, 0, 1.5f);
      shot.focus = body(Ronaldo) * .5f + (T.phase == 1 ? body(Messi) * .2f + meet * .3f
                                                       : b.Get2D() * .3f + meet * .2f) + Vector3(0, 0, .85f);
      shot.fov = 34;
      id = 29;
    } else if (T.leg == 3 || (T.phase == 0 && since < StrikeFollow)) {
      // The strike: low, behind and beside him, the whole of him, the ball and the goal.
      const Vector3 dir = TrailerFlat(T.corner - meet).GetNormalized(goalwards);
      const Vector3 right = dir.GetRotated2D(-.5f * pi) * a;
      if (T.lastShot != 30)
        T.camWay = meet;
      const float k = T.leg == 3 ? 0.f : float(since) / float(StrikeFollow);
      shot.eye = T.camWay - dir * 7.4f + right * 2.7f + Vector3(0, 0, .58f);
      shot.focus = T.camWay + dir * (1.4f + k) - right * .55f + Vector3(0, 0, 1.20f + .25f * k);
      shot.fov = 33;
      smooth = false;
      id = 30;
    } else if (T.phase == 0) {
      // The flight: behind the ball, the corner of the goal comes nearer.
      const Vector3 v = ball->GetMovement();
      const Vector3 dir = v.GetLength() > 1.f ? v.GetNormalized() : goalwards;
      shot.eye = b - TrailerFlat(dir).GetNormalized(goalwards) * 5.2f + Vector3(0, 0, .55f);
      shot.focus = b + dir * 8.f;
      shot.fov = 44;
      smooth = false;  // locked to the ball: no lag behind a 33 m/s shot
      id = 31;
    } else {
      // The dive, the ball over the glove, the net: one take from the edge of the six-yard box.
      shot = NetShotAt(T, 0.f);
      smooth = false;
      id = 32;
    }
  } else if (T.stage >= 3) {
    const float a = T.attack;
    const unsigned long g = t - T.goalAt;
    if (T.stage == 3 && g < NetShotEnd) {
      // The net takes the ball, the frame trembles: still the same take, the lens goes closer.
      shot = NetShotAt(T, float(g) / float(NetShotEnd));
      id = 32;
    } else if (T.stage == 3 && g < KeeperShotEnd && T.keeper) {
      const Vector3 k = T.keeper->GetPosition();
      const float s = k.coords[1] < 0 ? 1.f : -1.f;
      shot.eye = k + Vector3(-a * 4.2f, s * 2.4f, .85f) + Hand(seconds, .012f);
      shot.focus = k + Vector3(0, 0, .55f);
      shot.fov = 36;
      smooth = true;
      id = 41;
    } else if (T.stage == 3 && g < FansShotEnd) {
      const float k = float(g - KeeperShotEnd) / float(FansShotEnd - KeeperShotEnd);
      shot = ShotOf(ufg::SampleFanShot(ufg::kDescent_ms + (unsigned long)(k * (ufg::kHomeFanShot_ms - 20))));
      shot.eye += Hand(seconds * 2.2f, .035f);  // the operator jumps as well
      shot.fov -= 8.f;
      id = 42;
    } else if (T.scene.ready && T.scene.actors[0].clip == TrailerJoy) {
      const float k = Smooth(float(g - FansShotEnd) / float(TeamShotEnd - FansShotEnd));
      const Vector3 front = T.scene.run;
      shot.eye = T.scene.landing + front.GetRotated2D(-.5f + .55f * k) * (5.4f - .7f * k) +
                 Vector3(0, 0, .95f + .35f * k) + Hand(seconds, .014f);
      shot.focus = T.scene.landing - front * .5f + Vector3(0, 0, 1.28f);
      shot.fov = 36;
      id = 43;
    } else if (T.scene.ready) {
      int width = 0, height = 0, bpp = 0;
      GetScene2D()->GetContextSize(width, height, bpp);
      const auto frame = ufg::SampleGoalCamera(T.scene, T.sceneTime,
                                               height > 0 ? float(width) / height : 16.f / 9.f);
      shot.eye = frame.position;
      shot.focus = frame.focus;
      if (frame.shot == 1 || frame.shot == 2) {
        // From the other side of his run: their own supporters are behind them, not the visitors'.
        const Vector3 off = (shot.eye - T.scene.landing).Get2D(), f = T.scene.run;
        const float angle = std::fabs(std::atan2(f.coords[0] * off.coords[1] - f.coords[1] * off.coords[0],
                                                 f.GetDotProduct(off)));
        const Vector3 turned = f.GetRotated2D(frame.shot == 1 ? -.62f : -.34f - .6f * angle) * off.GetLength();
        shot.eye = T.scene.landing + turned + Vector3(0, 0, frame.position.coords[2]);
      }
      shot.fov = frame.fov;
      if (frame.shot == 4) {
        // The last picture of the film: the five together, faces to the lens, their stand behind.
        const float length = float(ufg::GoalStyleDuration(TrailerJump));
        const float k = Smooth((T.sceneTime - ufg::GoalStyleStart(TrailerJump) - .66f * length) / (.34f * length));
        const Vector3 f = T.scene.run;
        shot.eye = T.scene.landing + f.GetRotated2D(-.44f - .16f * k) * (5.4f + .9f * k) +
                   Vector3(0, 0, 1.10f + .55f * k) + Hand(seconds, .012f);
        shot.focus = T.scene.landing - f * (.5f + .3f * k) + Vector3(0, 0, 1.24f + .16f * k);
        shot.fov = 40.f;
      }
      id = 50 + frame.shot;
    }
  }
  if (!id)
    return false;
  const bool cut = id != T.lastShot;
  if (cut) {
    T.lastShot = id;
    T.camValid = false;  // hard cut between shots
    T.hidden.clear();
  }
  if (!T.camValid || !smooth) {
    T.camEye = shot.eye;
    T.camFocus = shot.focus;
    T.camFov = shot.fov;
    T.camValid = true;
  } else {
    T.camEye = T.camEye * .90f + shot.eye * .10f;
    T.camFocus = T.camFocus * .86f + shot.focus * .14f;
    T.camFov = T.camFov * .92f + shot.fov * .08f;
  }
  if (T.stage == 2) {
    // Nobody but the five of the story may stand between the lens and its subject: who does, or
    // comes right in front of it, is left out of the shot (PutTrailerWalkout).
    for (const auto& entry : T.base) {
      const Vector3 p = GetPlayer(entry.first)->GetPosition(), line = (T.camFocus - T.camEye).Get2D();
      const float length2 = std::max(.01f, line.GetDotProduct(line));
      const Vector3 from = (p - T.camEye).Get2D();
      const float k = from.GetDotProduct(line) / length2;
      const float off = (from - line * std::clamp(k, 0.f, 1.f)).GetLength();
      if (k > -.05f && k < .85f && (off < (cut ? 1.1f : .6f) || from.GetLength() < (cut ? 3.2f : 1.9f)))
        T.hidden.insert(entry.first);
    }
    const int subject = id == 24 || id == 23 ? Neymar : id == 25 || id == 27 ? Messi
                        : id == 28 || id == 30 ? Ronaldo : id == 33 ? Abdujabborov : -1;
    if (subject >= 0) {
      const Vector3 eye = T.camEye.Get2D(), line = T.star[subject]->GetPosition() - eye;
      for (int star = 0; star < StarCount; star++) {
        const Vector3 from = T.star[star]->GetPosition() - eye;
        const float k = from.GetDotProduct(line) / std::max(.01f, line.GetDotProduct(line));
        if (star != subject && k > -.1f && k < .9f && (from - line * k).GetLength() < 1.5f)
          T.hidden.insert(T.star[star]->GetID());
      }
    }
    if (cut)
      for (int star = 0; star < StarCount; star++)
        for (const auto& entry : T.base)
          for (float ahead : {0.f, .5f}) {
            Player* other = GetPlayer(entry.first);
            const Vector3 eye = T.camEye.Get2D();
            const Vector3 line = T.star[star]->GetPosition() + T.star[star]->GetMovement() * ahead - eye;
            const Vector3 from = other->GetPosition() + other->GetMovement() * ahead - eye;
            const float length = line.GetLength();
            if (length > 13.f || length < .1f)
              continue;
            const float k = from.GetDotProduct(line) / (length * length);
            if (k > 0.f && k < .97f && (from - line * k).GetLength() < .85f)
              T.hidden.insert(entry.first);
          }
  }
  TrailerLook(T.camEye, T.camFocus, cameraOrientation, cameraNodeOrientation);
  cameraNodePosition = T.camEye;
  cameraFOV = T.camFov;
  cameraNearCap = .3f;
  cameraFarCap = 260.f;
  return true;
}

// Whom a star looks at: the man he is about to find, or the ball that comes to him.
bool Match::TrailerEyes(const PlayerBase* player, Vector3& target) const {
  const auto& T = trailer;
  if (!T.active || T.stage != 2 || T.leg >= LegCount)
    return false;
  const Leg& leg = Legs[T.leg];
  if (T.phase == 0 && player == T.star[leg.from] && actualTime_ms - T.phaseStart > 330) {
    target = T.star[leg.to]->GetPosition() + Vector3(0, 0, 1.5f);
    return true;
  }
  if (T.phase == 2 && player == T.star[leg.to]) {
    target = ball->Predict(0);
    return true;
  }
  return false;
}

// How far the keeper of the film is stretched towards the corner now (side: the sign of its y).
float Match::TrailerDive(const PlayerBase* player, float& side) const {
  const auto& T = trailer;
  if (!T.active || !T.diveAt || player != T.keeper || previousPutTime_ms < T.diveAt)
    return 0.f;
  side = T.corner.coords[1] < 0 ? -1.f : 1.f;
  return DiveStretch(float(previousPutTime_ms - T.diveAt));
}

// The people of the opening, after the live Put: an empty pitch, then the two columns.
void Match::PutTrailerWalkout(unsigned long putTime_ms) {
#ifdef __ANDROID__
  auto& T = trailer;
  if (T.active && T.stage == 2)
    for (int id : T.hidden)
      if (HumanoidBase* body = GetPlayer(id)->CastHumanoid())
        body->HideMobileBody();
  if (!T.active || (T.stage > 1 && !trailerWalkRendered))
    return;
  const bool walking = T.stage <= 1 && putTime_ms + 100 >= WalkStart && putTime_ms < WalkEnd + 100;
  std::vector<PlayerBase*> crew;
  GetOfficialPlayers(crew);
  if (walking || trailerWalkRendered) {
    const unsigned long render = walking ? std::max(putTime_ms, WalkStart) : 0;
    for (int side = 0; side < 2; side++)
      for (size_t i = 0; i < T.column[side].size(); i++)
        if (T.column[side][i])
          T.column[side][i]->PutMobileBreakPresentation(walking ? 3 : 0, render, side * 16 + int(i));
    for (size_t i = 0; i < crew.size(); i++)
      crew[i]->PutMobileBreakPresentation(walking ? 3 : 0, render, 32 + int(i));
  }
  trailerWalkRendered = walking;
  if (T.stage > 1)
    return;
  if (!walking) {
    std::vector<Player*> everyone;
    GetActiveTeamPlayers(0, everyone);
    GetActiveTeamPlayers(1, everyone);
    for (auto* p : everyone)
      if (HumanoidBase* body = p->CastHumanoid())
        body->HideMobileBody();
    for (auto* p : crew)
      if (HumanoidBase* body = static_cast<PlayerOfficial*>(p)->CastHumanoid())
        body->HideMobileBody();
  }
  officials->GetFlagGeom(0)->SetPosition(Vector3(0, 0, -1000), false);
  officials->GetFlagGeom(1)->SetPosition(Vector3(0, 0, -1000), false);
#else
  (void)putTime_ms;
#endif
}
