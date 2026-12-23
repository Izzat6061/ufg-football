// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-12-23; see MODIFICATIONS.md and
// NOTICE-UFG.md. 2027.60 pressing and tackling.
//
// One rule book for everybody who defends:
//  * a computer-controlled team-mate of the user closes the man with the ball down, stands on the
//    dangerous line and waits. He never takes the ball off his feet - the tackle is the user's;
//  * the user's tackle is decided by where he stands and when he goes in, not by dice;
//  * the second man comes at an angle, onto the line of the pass or the shot, for three to four
//    seconds, then he has to go back - and the place he left stays open meanwhile;
//  * pressing costs breath and strength, and a tired man is slower in everything;
//  * the stick decides where the defender runs, the help only takes out the error of the thumb.
//
// Pure functions over fixed-size arrays: no allocation, no access to the match. Every number that
// matters for the balance is in PressingConfig.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>

#include "base/math/vector3.hpp"
#include "mobilethroughpass.hpp"

namespace ufg {
using blunted::Vector3;

struct PressingConfig {
  // --- Roles -------------------------------------------------------------------------------------
  float atFeet = .95f;            // m: a ball nearer than this to the carrier is at his feet
  float atFeetHeight = .5f;       // m
  int hisBall_ms = 700;           // so long after his last touch it is still his ball
  float ownDribble = 1.6f;        // m, and ms: a ball our own man dribbles is not at a rival's feet
  int ownDribble_ms = 1500;
  float containDistance = 1.75f;  // m: how close the first man stands off the carrier ...
  float containSprint = 1.0f;     // m more against a man at full speed
  float laneShade = .32f;         // 0 straight between him and the goal .. 1 on the dangerous line
  float mateTakesOver = 6.5f;     // m: with the user's man further away a team-mate closes down
  float mateLetsGo = 4.5f;        // m: and leaves it to the user's man again from here
  // --- The dangerous line ------------------------------------------------------------------------
  float passReach = 32.f;       // m
  float shotReach = 27.f;       // m from the goal: the shot is a line as well
  float threatForward = 1.15f;  // weight of ground won towards the goal
  float threatOpen = .55f;      // weight of the room around the receiver
  float threatShot = 1.05f;     // weight of a clear shot
  float laneWidth = 1.6f;       // m: a defender this close to the line closes it
  // --- Switching (all in milliseconds of "how soon is he where he is needed") --------------------
  float wrongSide = 650.f;      // behind the ball, seen from our goal
  float onTheLine = 240.f;      // bonus: already stands on the dangerous line
  float leavesLine = 160.f;     // a defender pulled out of the back line
  float keepCandidate = 150.f;  // the shown candidate stays, no flicker
  float freeBall = 4.5f;        // m/s: faster and not at somebody's feet = on its way
  int switchEvery_ms = 50;      // how often the candidate is worked out
  // --- The second man ----------------------------------------------------------------------------
  float coverDistance = 2.4f;   // m from the carrier, on the line
  float coverAngle = .61f;      // rad (35 deg): never beside the first man
  float secondManReach = 24.f;  // m: nobody further away is sent
  float pressMin = 3.f;         // s without a pause, a man without stamina ...
  float pressMax = 4.f;         // ... and one with the best
  float pressRest = 4.5f;       // s of cooldown, he goes back to his place
  float pressRecovers = .6f;    // s given back per second in which he does not press
  float nextSecond = 1.2f;       // s until another man may go when the first one has to rest
  float keepSecond = .35f;      // s: another man must be this much quicker
  float openedZone = 5.5f;      // m he has left his place by: the zone behind him is open
  // --- Stamina -----------------------------------------------------------------------------------
  float pressStamina = 2.25f;                      // times the ordinary cost of a run (2 .. 2.5)
  float pressBreath = 2.1f;                        // the same for the short breath of a sprint
  float breathTired = .55f, breathSpent = .10f;    // thresholds of the breath
  float staminaTired = .70f, staminaSpent = .30f;  // thresholds of the strength for the match
  float spentSpeed = .90f;                         // what is left of it when he is spent
  float spentAcceleration = .70f;
  float spentTurn = .74f;
  float spentTiming = .62f;
  // --- Soft assist -------------------------------------------------------------------------------
  float assistRange = 7.f;    // m
  float assistPlain = .16f;   // rad: at most 9 deg without a button
  float assistPress = .42f;   // rad: at most 24 deg while Press is held
  float assistFull = .45f;    // rad: thumb this near to the right way: the whole help
  float assistOff = .90f;     // rad: thumb further away: he wants something else, no help
  float assistSmooth = .11f;  // s
  float assistBrake = 2.6f;   // m: from here on he slows down to the pace of the dribbler
  // --- The tackle of the user --------------------------------------------------------------------
  // The computer's own defenders against the user: nobody pokes the ball away in the instant he
  // arrives; he has to have stood off the dribbler for this long (s), and the level adds to it.
  float cpuReach = 2.5f;
  float cpuPause = 7.f;  // s; a timid side (CpuProfile::hunt below 1) sends its second man less often
  float cpuSettles = .42f;
  float tackleSoon = 1.35f;  // the button lights up when he will be this near in .25 s
  float tackleReach = 2.2f;   // m to the ball: a tap of Press is a tackle
  int tackleWindow_ms = 650;  // the tap counts for so long
  int tackleMiss_ms = 650;    // off balance after a tackle that found no ball
  float tackleWins = .50f;    // quality needed for the ball
  float tackleClean = .72f;   // and to keep it
};
inline constexpr PressingConfig Pressing{};

inline float PressEase(float a, float b, float v) {
  const float t = std::clamp((v - a) / (b - a), 0.f, 1.f);
  return t * t * (3.f - 2.f * t);
}

// --- What the system looks at: a snapshot without pointers, all of it in a few cache lines
// --------
struct PressMan {
  Vector3 position, velocity;
  float topSpeed = 7.6f;
  int id = -1;
  bool keeper = false;
  bool user = false;   // under a human's control
  bool rests = false;  // has pressed and is on his way back
  bool back = false;   // plays in the back line
};
struct PressSquad {
  std::array<PressMan, 11> man;
  int count = 0;
  void Clear() { count = 0; }
  void Add(const PressMan& m) {
    if (count < int(man.size()))
      man[count++] = m;
  }
  int Find(int id) const {
    for (int i = 0; i < count; i++)
      if (man[i].id == id)
        return i;
    return -1;
  }
};
inline float DistanceToLine(const Vector3& point, const Vector3& from, const Vector3& to) {
  const Vector3 way = (to - from).Get2D(), relative = (point - from).Get2D();
  const float length2 = std::max(.01f, way.GetDotProduct(way));
  const float t = std::clamp(relative.GetDotProduct(way) / length2, 0.f, 1.f);
  return (relative - way * t).GetLength();
}

// --- The most dangerous pass or shot of the man with the ball
// -------------------------------------
struct PressDanger {
  Vector3 target;
  float value = 0.f;
  int receiver = -1;  // index in the squad of the attackers, -1: the goal
};
inline PressDanger MostDangerousLine(const Vector3& carrier, int carrierId,
                                     const PressSquad& attackers, const PressSquad& defenders,
                                     const Vector3& ourGoal, const PressingConfig& c = Pressing) {
  PressDanger best;
  best.target = ourGoal;
  const float toGoal = (ourGoal - carrier).Get2D().GetLength();
  // In the middle a shot is worth more than from the wing.
  const float central = std::clamp(1.f - (std::fabs(carrier.coords[1]) - 6.f) / 18.f, .2f, 1.f);
  best.value =
      std::max(.05f, c.threatShot * central * (1.f - PressEase(12.f, c.shotReach, toGoal)));
  for (int i = 0; i < attackers.count; i++) {
    const PressMan& mate = attackers.man[i];
    if (mate.keeper || mate.id == carrierId)
      continue;
    const Vector3 at = mate.position.Get2D() + mate.velocity.Get2D() * .35f;
    const float distance = (at - carrier).Get2D().GetLength();
    if (distance < 4.f || distance > c.passReach)
      continue;
    const float won = (toGoal - (ourGoal - at).Get2D().GetLength()) / 22.f;
    float room = 8.f, lane = 4.f;
    for (int d = 0; d < defenders.count; d++) {
      if (defenders.man[d].keeper)
        continue;
      const Vector3 p = defenders.man[d].position.Get2D();
      room = std::min(room, (p - at).GetLength());
      if ((p - carrier.Get2D()).GetLength() > 3.f)  // the man on the ball is the one we place
        lane = std::min(lane, DistanceToLine(p, carrier, at));
    }
    const float open = PressEase(c.laneWidth * .5f, c.laneWidth * 1.8f, lane);
    const float value = (.35f + c.threatForward * won + c.threatOpen * std::min(1.f, room / 7.f)) *
                        (.25f + .75f * open) * (1.f - .4f * PressEase(18.f, c.passReach, distance));
    if (value > best.value) {
      best.value = value;
      best.target = at;
      best.receiver = i;
    }
  }
  return best;
}

// --- Where the pressing men stand
// ----------------------------------------------------------------- The first man: between the ball
// and the goal, leaning towards the dangerous line.
inline Vector3 ContainSpot(const Vector3& carrier, const Vector3& carrierVelocity,
                           const PressDanger& danger, const Vector3& ourGoal,
                           const PressingConfig& c = Pressing) {
  const Vector3 goalWay = (ourGoal - carrier).Get2D().GetNormalized(Vector3(1, 0, 0));
  const Vector3 lane = (danger.target - carrier).Get2D().GetNormalized(goalWay);
  // A pass back is not worth standing on the wrong side of him.
  const float share = c.laneShade * PressEase(-.2f, .5f, lane.GetDotProduct(goalWay));
  const Vector3 way = (goalWay * (1.f - share) + lane * share).GetNormalized(goalWay);
  const float fast = PressEase(3.f, 7.f, carrierVelocity.Get2D().GetLength());
  return carrier.Get2D() + way * (c.containDistance + c.containSprint * fast);
}
// The second man: on the line itself and at least 35 degrees away from the first one. He comes
// along the line - onto its far end first, then towards the ball - so the pass is closed all the
// way.
inline Vector3 CoverSpot(const Vector3& carrier, const Vector3& man, const Vector3& firstMan,
                         const PressDanger& danger, const Vector3& ourGoal,
                         const PressingConfig& c = Pressing) {
  const Vector3 goalWay = (ourGoal - carrier).Get2D().GetNormalized(Vector3(1, 0, 0));
  Vector3 lane = (danger.target - carrier).Get2D().GetNormalized(goalWay);
  const Vector3 first = (firstMan - carrier).Get2D();
  if (first.GetLength() < 5.f) {
    const Vector3 f = first.GetNormalized(goalWay);
    const float turn = std::atan2(f.coords[0] * lane.coords[1] - f.coords[1] * lane.coords[0],
                                  f.GetDotProduct(lane));
    if (std::fabs(turn) < c.coverAngle) {
      // The first man closes this line already: the second one takes the side he comes from.
      const Vector3 own = (man - carrier).Get2D();
      const float side = f.coords[0] * own.coords[1] - f.coords[1] * own.coords[0];
      const float a = side >= 0.f ? c.coverAngle : -c.coverAngle;
      lane = Vector3(f.coords[0] * std::cos(a) - f.coords[1] * std::sin(a),
                     f.coords[0] * std::sin(a) + f.coords[1] * std::cos(a), 0);
    }
  }
  const Vector3 relative = (man - carrier).Get2D();
  const float along = relative.GetDotProduct(lane);
  const float aside = (relative - lane * along).GetLength();
  const float out = std::clamp(.75f * aside, 0.f, 5.f) * PressEase(-3.f, 3.f, along);
  return carrier.Get2D() + lane * (c.coverDistance + out);
}
// Movement towards such a place: at a sprint from far away, near it with the pace of the carrier.
struct PressMove {
  Vector3 direction;
  float velocity = 0.f;
  float distance = 0.f;
};
inline PressMove MoveToSpot(const Vector3& man, const Vector3& spot, const Vector3& carrierVelocity,
                            const Vector3& facing, float topSpeed) {
  const Vector3 way = (spot - man).Get2D();
  Vector3 wish = carrierVelocity.Get2D() * .9f + way * 2.4f;
  PressMove move;
  move.distance = way.GetLength();
  if (move.distance > 6.f)
    wish = way.GetNormalized(facing) * topSpeed;
  move.velocity = std::min(topSpeed, wish.GetLength());
  move.direction = wish.GetNormalized(facing);
  return move;
}

// --- Switching
// ------------------------------------------------------------------------------------
struct SwitchView {
  Vector3 ball, ballVelocity;
  Vector3 carrier, carrierVelocity, ourGoal;
  int carrierId = -1;
  bool atFeet = true;
  float wetness = 0.f;
};
// Milliseconds until this man is in a right defensive position, with everything that speaks for and
// against him. The ball on its way: to where he can meet it. The ball at the feet: to the place
// between it and the goal, or - when the user already stands there - onto the dangerous line.
inline float SwitchCost(const PressMan& man, const SwitchView& v, const PressDanger& danger,
                        bool userIsOnHim, const PressingConfig& c = Pressing) {
  const Vector3 goalWay = (v.ourGoal - v.carrier).Get2D().GetNormalized(Vector3(1, 0, 0));
  float cost;
  const float ballSpeed = v.ballVelocity.Get2D().GetLength();
  if (!v.atFeet && ballSpeed > c.freeBall) {
    const Vector3 way = v.ballVelocity.Get2D() / ballSpeed;
    const RollingBall roll(ballSpeed, v.wetness);
    cost = 1e6f;
    for (int i = 1; i <= 12; i++) {
      const float t = i * .2f;
      const Vector3 at = v.ball.Get2D() + way * roll.Way(t);
      const float needs = RunnerTime(man.position, man.velocity, man.topSpeed, at);
      cost = std::min(cost, 1000.f * std::max(needs, t) + 500.f * std::max(0.f, needs - t));
      if (needs <= t)
        break;
    }
    // Both who come to the end of the pass and who stand behind it are right; who is behind the
    // ball only runs after it.
    const float behind = (v.carrier - man.position).Get2D().GetDotProduct(goalWay);
    cost += c.wrongSide * .5f * PressEase(1.f, 6.f, behind);
  } else {
    Vector3 spot = v.carrier + goalWay * c.containDistance;
    if (userIsOnHim) {
      const float share = danger.receiver >= 0 ? .72f : .35f;
      spot = v.carrier + (danger.target - v.carrier) * share;
    } else {
      for (int i = 0; i < 2; i++) {
        const float t = std::min(1.1f, RunnerTime(man.position, man.velocity, man.topSpeed, spot));
        spot = v.carrier + v.carrierVelocity * (t * .8f) + goalWay * c.containDistance;
      }
    }
    cost = 1000.f * RunnerTime(man.position, man.velocity, man.topSpeed, spot);
    const float behind = (v.carrier - man.position).Get2D().GetDotProduct(goalWay);
    cost += c.wrongSide * PressEase(.3f, 3.5f, behind);
  }
  const float lane = DistanceToLine(man.position, v.carrier, danger.target);
  cost -= c.onTheLine * (1.f - PressEase(c.laneWidth * .5f, c.laneWidth * 1.5f, lane));
  if (man.back && !userIsOnHim)
    cost += c.leavesLine * PressEase(8.f, 16.f, (man.position - v.carrier).Get2D().GetLength());
  return cost;
}
// Index in `own` of the man the Switch button gives next, -1: nobody. `held` is the id shown so
// far.
inline int NextDefender(const PressSquad& own, const SwitchView& v, const PressDanger& danger,
                        int held, const PressingConfig& c = Pressing) {
  const Vector3 goalWay = (v.ourGoal - v.carrier).Get2D().GetNormalized(Vector3(1, 0, 0));
  bool userIsOnHim = false;
  for (int i = 0; i < own.count; i++) {
    const Vector3 off = (own.man[i].position - v.carrier).Get2D();
    userIsOnHim |= own.man[i].user && off.GetLength() < 3.2f && off.GetDotProduct(goalWay) > -.3f;
  }
  int best = -1;
  float bestCost = 1e9f;
  for (int i = 0; i < own.count; i++) {
    const PressMan& man = own.man[i];
    if (man.keeper || man.user)
      continue;
    float cost = SwitchCost(man, v, danger, userIsOnHim, c);
    if (man.id == held)
      cost -= c.keepCandidate;
    if (cost < bestCost - .01f ||
        (std::fabs(cost - bestCost) <= .01f && best >= 0 && man.id < own.man[best].id)) {
      bestCost = cost;
      best = i;
    }
  }
  return best;
}

// --- The clock of one pressing man
// ----------------------------------------------------------------
struct PressClock {
  float spent = 0.f;          // s of pressing without a rest
  unsigned long restsTo = 0;  // ms of match time; until then he may not press
  float near = 0.f;           // s he has been within a lunge of the man with the ball
  bool Resting(unsigned long now) const { return now < restsTo; }
  // One step. True while he may go on.
  bool Press(float seconds, float stamina, unsigned long now, const PressingConfig& c = Pressing) {
    if (Resting(now))
      return false;
    spent += seconds;
    if (spent < c.pressMin + (c.pressMax - c.pressMin) * std::clamp(stamina, 0.f, 1.f))
      return true;
    spent = 0.f;
    restsTo = now + (unsigned long)(c.pressRest * 1000.f);
    return false;
  }
  void Rest(float seconds, const PressingConfig& c = Pressing) {
    spent = std::max(0.f, spent - seconds * c.pressRecovers);
  }
};
// Index of the second man, -1: nobody may go. `first` is the man already on the ball.
inline int SecondMan(const PressSquad& own, const Vector3& carrier, const Vector3& carrierVelocity,
                     int first, int previous, const PressDanger& danger, const Vector3& ourGoal,
                     const PressingConfig& c = Pressing) {
  const int f = own.Find(first);
  const Vector3 ahead = carrier + carrierVelocity * .35f;
  const Vector3 firstMan = f >= 0 ? own.man[f].position : ahead + Vector3(1000, 0, 0);
  const Vector3 goalWay = (ourGoal - carrier).Get2D().GetNormalized(Vector3(1, 0, 0));
  int best = -1;
  float bestTime = 1e9f;
  for (int i = 0; i < own.count; i++) {
    const PressMan& man = own.man[i];
    if (man.keeper || man.user || man.rests || man.id == first ||
        (man.position - carrier).Get2D().GetLength() > c.secondManReach)
      continue;
    const Vector3 spot = CoverSpot(ahead, man.position, firstMan, danger, ourGoal, c);
    float time = RunnerTime(man.position, man.velocity, man.topSpeed, spot);
    time += .5f * PressEase(1.f, 7.f, (carrier - man.position).Get2D().GetDotProduct(goalWay));
    if (man.id == previous)
      time -= c.keepSecond;
    if (time < bestTime) {
      bestTime = time;
      best = i;
    }
  }
  return best;
}

// --- Stamina
// --------------------------------------------------------------------------------------
struct PressCondition {
  float speed = 1.f, acceleration = 1.f, turn = 1.f, timing = 1.f;
};
// `strength` is what is left for the match, `breath` what is left for the next sprints (0 .. 1).
// Above the thresholds nothing changes; below them it goes smoothly down to the "spent" values.
inline PressCondition Condition(float strength, float breath, const PressingConfig& c = Pressing) {
  const float winded = 1.f - PressEase(c.breathSpent, c.breathTired, breath);
  const float tired =
      std::max(winded, .8f * (1.f - PressEase(c.staminaSpent, c.staminaTired, strength)));
  PressCondition p;
  p.speed = 1.f - (1.f - c.spentSpeed) * winded;  // the strength is in GetMaxVelocity already
  p.acceleration = 1.f - (1.f - c.spentAcceleration) * tired;
  p.turn = 1.f - (1.f - c.spentTurn) * tired;
  p.timing = 1.f - (1.f - c.spentTiming) * tired;
  return p;
}

// --- Soft assist
// ---------------------------------------------------------------------------------- The user's
// defender near a dribbler. The stick is followed; when it points roughly at where he can cut the
// dribbler off, the way is bent towards that place by a few degrees and - with the dribbler close -
// the pace is taken back to his, so that a thumb a little off does not send the defender past him.
// A stick that points elsewhere is left alone.
struct SoftAssist {
  float turn = 0.f;   // rad, what the help adds at the moment (smoothed)
  float brake = 0.f;  // 0 .. 1
  void Reset() { turn = brake = 0.f; }
  // `direction` and `velocity` come from the stick and are corrected in place.
  void Step(Vector3& direction, float& velocity, const Vector3& man, const Vector3& carrier,
            const Vector3& carrierVelocity, const Vector3& ourGoal, bool press, float seconds,
            const PressingConfig& c = Pressing) {
    const Vector3 to = (carrier - man).Get2D();
    const float gap = to.GetLength();
    float wantTurn = 0.f, wantBrake = 0.f;
    if (gap > .3f && gap < c.assistRange && velocity > .5f) {
      const Vector3 goalWay = (ourGoal - carrier).Get2D().GetNormalized(Vector3(1, 0, 0));
      const float meet = std::clamp(gap / std::max(3.f, velocity + 1.f), 0.f, .7f);
      const Vector3 aim = to + carrierVelocity.Get2D() * meet + goalWay * std::min(.9f, gap * .3f);
      const float off =
          std::atan2(direction.coords[0] * aim.coords[1] - direction.coords[1] * aim.coords[0],
                     direction.GetDotProduct(aim));
      const float means = 1.f - PressEase(c.assistFull, c.assistOff, std::fabs(off));
      const float near = 1.f - PressEase(c.assistRange * .6f, c.assistRange, gap);
      const float most = press ? c.assistPress : c.assistPlain;
      wantTurn = std::clamp(off, -most, most) * means * near;
      wantBrake =
          means * (1.f - PressEase(c.assistBrake * .55f, c.assistBrake, gap)) * (press ? 1.f : .6f);
    }
    const float step = 1.f - std::exp(-seconds / c.assistSmooth);
    turn += (wantTurn - turn) * step;
    brake += (wantBrake - brake) * step;
    if (std::fabs(turn) > .002f) {
      const float s = std::sin(turn), k = std::cos(turn);
      direction = Vector3(direction.coords[0] * k - direction.coords[1] * s,
                          direction.coords[0] * s + direction.coords[1] * k, 0);
    }
    // The pace he may bring into the duel: the dribbler's along this way, and a stride more.
    const float his = std::max(0.f, carrierVelocity.Get2D().GetDotProduct(direction));
    velocity +=
        (std::min(velocity, his + 1.6f + .9f * std::max(0.f, gap - 1.f)) - velocity) * brake;
  }
};

// --- The user's tackle
// ----------------------------------------------------------------------------
struct TackleInput {
  Vector3 man, manVelocity, facing;  // the tackler
  Vector3 carrier, carrierVelocity;  // the man with the ball
  Vector3 ball;
  float seconds = 0.f;  // since the tap of the button
  float timing = 1.f;   // PressCondition::timing
  float tackle = .6f;   // skills, 0 .. 1
  float dribble = .6f;
  bool cutting = false;  // the carrier is changing his direction at this moment
  float level = 0.f;     // difficulty, -.1 .. .1
};
// 0 .. 1; no dice. From the front or the side of the ball, at the moment it is away from his foot,
// under control: a clean tackle. Through his back, at full speed past him, too early: no ball.
inline float TackleQuality(const TackleInput& t) {
  const Vector3 toBall = (t.ball - t.man).Get2D(), toCarrier = (t.carrier - t.man).Get2D();
  const Vector3 ballFromHim = (t.ball - t.carrier).Get2D();
  const Vector3 look = toBall.GetNormalized(t.facing);
  // Is his body in the way? 1 = he stands exactly between.
  const float inWay = toCarrier.GetLength() < toBall.GetLength()
                          ? PressEase(.55f, .97f, look.GetDotProduct(toCarrier.GetNormalized(look)))
                          : 0.f;
  const float loose = PressEase(.35f, .95f, ballFromHim.GetLength());
  const float facing =
      PressEase(-.2f, .8f, t.facing.Get2D().GetNormalized(look).GetDotProduct(look));
  const float pass = (t.manVelocity - t.carrierVelocity).Get2D().GetLength();
  const float rush = PressEase(3.5f, 7.5f, pass);
  const float reach = PressEase(.7f, 1.7f, toBall.GetLength());
  const float stale = PressEase(.35f, .75f, t.seconds);
  float q = .60f + .26f * loose + .10f * (facing - .5f) + .22f * (t.tackle - t.dribble) -
            .50f * inWay * (1.f - .5f * loose) - .22f * rush - .16f * reach - .16f * stale -
            t.level;
  if (t.cutting)
    q -= .10f;
  // A tired man comes a moment too late.
  q -= .42f * (1.f - t.timing);
  return std::clamp(q, 0.f, 1.f);
}
}  // namespace ufg
