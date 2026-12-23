// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-12-23; see MODIFICATIONS.md and
// NOTICE-UFG.md. 2027.60 the through ball. It was a pass with a small lead: measured over 189 balls
// the mate met it one metre BEHIND the place he had stood on, at 2 m/s. Now it is played as in
// football: into the space in front of him. The point is chosen first - where he can be at a sprint
// before any opponent and before the keeper, behind the last line if there is room - and the ball
// gets exactly the pace that brings it there together with him.
#pragma once
#include <vector>

#include "base/math/vector3.hpp"
#include "mobilecontrol.hpp"

namespace ufg {
using blunted::Vector3;
struct MobilePassRunner {
  Vector3 position, velocity;
  int id;
  bool goalkeeper = false;
  float topSpeed = 7.6f;  // m/s
};
struct MobileThroughPlan {
  Vector3 target;           // where he and the ball meet
  float duration = 1.f;     // s from the kick
  float speed = 14.f;       // of the ball at the kick, m/s
  float laneRisk = 0.f;     // 0 free .. 3 blocked
  float spaceSafety = 1.f;  // 0 an opponent is there first .. 1 he is alone
  float cost = 0.f;
  bool behindLine = false;
};
constexpr float ThroughTau = .55f;  // s: how fast a sprint builds up (measured with the clips)
constexpr float ThroughPitchX = 51.5f, ThroughPitchY = 33.f;  // the ball stays inside of these

inline float MobileThroughHold(float charge) {
  if (!std::isfinite(charge))
    charge = .15f;
  return std::clamp((charge - .15f) / .85f, 0.f, 1.f);
}
// Seconds a man needs to a point at a sprint, from the movement he already has.
inline float RunnerTime(const Vector3& position, const Vector3& velocity, float topSpeed,
                        const Vector3& point, float reaction = .1f) {
  const Vector3 way = (point - position).Get2D();
  const float distance = way.GetLength();
  if (distance < .05f)
    return 0.f;
  const Vector3 direction = way / distance;
  const float along = std::min(velocity.Get2D().GetDotProduct(direction), topSpeed);
  const float across = (velocity.Get2D() - direction * along).GetLength();
  // The reaction is over for a man who is on his way; a run to the side or back has to be turned.
  const float late = reaction * std::clamp(1.f - along / 4.f, 0.f, 1.f) + .035f * across;
  float low = 0.f, high = distance / (.35f * topSpeed) + 2.f * ThroughTau;
  for (int i = 0; i < 14; i++) {
    const float t = (low + high) * .5f;
    const float covered =
        topSpeed * t - (topSpeed - along) * ThroughTau * (1.f - std::exp(-t / ThroughTau));
    (covered < distance ? low : high) = t;
  }
  return (low + high) * .5f + late;
}
// A ball rolling on the grass (ballphysics.hpp: v' = -k v^2 - c, solved in closed form).
struct RollingBall {
  float k, c, phase, omega;
  RollingBall(float speed, float wetness) {
    const float grass = 1.f - .5f * std::clamp(wetness, 0.f, 1.f);
    k = .014f + .018f * grass;
    c = .95f * grass;
    omega = std::sqrt(k * c);
    phase = std::atan(std::max(speed, .01f) * std::sqrt(k / c));
  }
  float Rests() const { return phase / omega; }
  float Way(float t) const {
    return std::log(std::cos(phase - omega * std::min(t, Rests())) / std::cos(phase)) / k;
  }
  float Speed(float t) const {
    return std::sqrt(c / k) * std::tan(phase - omega * std::min(t, Rests()));
  }
};
// The pace at the kick with which it has rolled that far after that time.
inline float RollingSpeedFor(float distance, float seconds, float wetness) {
  float low = 2.f, high = 45.f;
  for (int i = 0; i < 14; i++) {
    const float speed = (low + high) * .5f;
    (RollingBall(speed, wetness).Way(seconds) < distance ? low : high) = speed;
  }
  return (low + high) * .5f;
}
// How surely somebody cuts it out: each opponent runs to the point of its way he reaches best.
inline float MobileThroughLaneRisk(const Vector3& origin, const Vector3& target, float duration,
                                   const std::vector<MobilePassRunner>& opponents,
                                   float speed = 0.f, float wetness = 0.f) {
  const Vector3 lane = (target - origin).Get2D();
  const float distance = lane.GetLength();
  if (distance < 1.f)
    return 0;
  const Vector3 direction = lane / distance;
  const RollingBall ball(speed > 0.f ? speed : RollingSpeedFor(distance, duration, wetness),
                         wetness);
  float risk = 0;
  for (const auto& opponent : opponents) {
    const Vector3 relative = (opponent.position - origin).Get2D();
    const float beside = std::fabs(relative.coords[0] * direction.coords[1] -
                                   relative.coords[1] * direction.coords[0]);
    if (beside > 1.5f + 7.f * duration)
      continue;
    float worst = -9.f;
    for (int i = 1; i <= 12; i++) {
      const float t = duration * float(i) / 12.f;
      const Vector3 at = direction * ball.Way(t);
      // He goes on the way he was going for a quarter of a second, then he starts for the ball.
      const Vector3 from = relative + opponent.velocity.Get2D() * std::min(t, .26f);
      const float runs = std::max(0.f, t - .26f);
      const float reach = .75f + 7.f * (runs - .4f * (1.f - std::exp(-runs / .4f)));
      worst = std::max(worst, reach - (at - from).GetLength());
    }
    risk += std::clamp((worst + .9f) / 1.5f, 0.f, 1.f);
  }
  return std::min(risk, 3.f);
}
// Who is at the meeting point first: seconds the runner has on the nearest of them.
inline float MobileThroughMargin(const Vector3& point, float duration,
                                 const std::vector<MobilePassRunner>& opponents, bool keeper) {
  float nearest = 9.f;
  for (const auto& opponent : opponents)
    if (opponent.goalkeeper == keeper)
      nearest = std::min(
          nearest, RunnerTime(opponent.position, opponent.velocity,
                              keeper ? 6.4f : opponent.topSpeed, point, keeper ? .35f : .25f));
  return nearest - duration;
}
// x (towards their goal, positive) of the second-last opponent: the offside line.
inline float LastLine(const std::vector<MobilePassRunner>& opponents, int side) {
  float last = -99.f, second = -99.f;
  for (const auto& opponent : opponents) {
    const float x = opponent.position.coords[0] * float(-side);
    if (x > last) {
      second = last;
      last = x;
    } else if (x > second) {
      second = x;
    }
  }
  return second;
}
inline bool MobileThroughOffside(const Vector3& origin, const MobilePassRunner& receiver, int side,
                                 const std::vector<MobilePassRunner>& opponents) {
  if (opponents.size() < 2)
    return false;
  const float line = std::max({LastLine(opponents, side), origin.coords[0] * float(-side), 0.f});
  return receiver.position.coords[0] * float(-side) > line + .25f;
}
// space: the direction asked for by the thumb (zero: towards the goal).
inline MobileThroughPlan PlanMobileThroughPass(const Vector3& origin,
                                               const MobilePassRunner& receiver, int side,
                                               float charge,
                                               const std::vector<MobilePassRunner>& opponents,
                                               float wetness = 0.f, bool lofted = false) {
  const float hold = MobileThroughHold(charge);
  const Vector3 run = receiver.velocity.Get2D();
  const float pace = run.GetLength();
  const Vector3 forward(float(-side), 0, 0);
  const Vector3 toGoal =
      (Vector3(55.f * float(-side), 0, 0) - receiver.position).Get2D().GetNormalized(forward);
  const Vector3 space = (forward * .8f + toGoal * .2f).GetNormalized(forward);
  // Along his run as soon as he really runs - unless he runs back, then he is sent the other way.
  const float runs =
      std::clamp((pace - 1.5f) / 4.f, 0.f, .85f) *
      std::clamp(run.GetNormalized(forward).GetDotProduct(forward) * 2.f + .8f, 0.f, 1.f);
  const Vector3 heading =
      (run.GetNormalized(forward) * runs + space * (1.f - runs)).GetNormalized(forward);
  const float line = opponents.size() < 2 ? 99.f : LastLine(opponents, side);
  const float hisX = receiver.position.coords[0] * float(-side);
  // A tap sends him five to nine metres on his way, the whole gauge up to sixteen; if he is close
  // to the last line the ball goes in behind it.
  float wanted = 4.5f + 7.5f * hold + .45f * std::clamp(pace, 0.f, 8.f);
  if (line - hisX > -1.f && line - hisX < 9.f)
    wanted = std::max(wanted, line - hisX + 4.f);
  wanted = std::min(wanted, 17.f);
  MobileThroughPlan best;
  best.cost = 10000.f;
  for (int step = 0; step < 9; step++) {
    const float lead = 3.f + 2.f * float(step);
    for (float turn : {0.f, -.26f, .26f, -.55f, .55f})
      // Hard enough to be there when he is, or a calmer ball (13.5 m/s on average) he waits for.
      for (float average : {19.f, 13.5f}) {
        Vector3 point = receiver.position.Get2D() + heading.GetRotated2D(turn) * lead;
        const Vector3 inside(std::clamp(point.coords[0], -ThroughPitchX, ThroughPitchX),
                             std::clamp(point.coords[1], -ThroughPitchY, ThroughPitchY), 0);
        const float outside = (point - inside).GetLength();
        point = inside;
        const float distance = (point - origin).Get2D().GetLength();
        if (distance < 3.f)
          continue;
        MobileThroughPlan plan;
        plan.target = point;
        const float needs =
            RunnerTime(receiver.position, receiver.velocity, receiver.topSpeed, point);
        float arrival = 6.f;
        if (lofted) {
          if (average < 19.f)
            continue;
          // It drops in front of him and he runs onto it after the bounce.
          plan.duration = std::max(needs, std::clamp(.75f + distance * .03f, .9f, 2.1f) + .15f);
          plan.speed = 0.f;
        } else {
          plan.duration = std::max(needs, distance / average);
          plan.speed = RollingSpeedFor(distance, plan.duration, wetness);
          arrival = RollingBall(plan.speed, wetness).Speed(plan.duration);
          plan.laneRisk =
              MobileThroughLaneRisk(origin, point, plan.duration, opponents, plan.speed, wetness);
        }
        const float defender = MobileThroughMargin(point, plan.duration, opponents, false);
        const float keeper = MobileThroughMargin(point, plan.duration, opponents, true);
        plan.spaceSafety = std::clamp((std::min(defender, keeper) + .5f) / 1.1f, 0.f, 1.f);
        plan.behindLine = point.coords[0] * float(-side) > line + .5f;
        plan.cost = plan.laneRisk * 1.5f + 1.1f * std::clamp((.35f - defender) / .9f, 0.f, 1.f) +
                    1.5f * std::clamp((.45f - keeper) / .8f, 0.f, 1.f) +
                    .085f * std::fabs(lead - wanted) + .45f * std::fabs(turn) + .5f * outside +
                    // He takes it in his stride: neither chased by it nor waiting for it.
                    .14f * std::max(0.f, arrival - 7.5f) + .12f * std::max(0.f, 3.f - arrival) +
                    .08f * std::max(0.f, plan.speed - 18.f) +
                    // A run round the ball: played across him it takes a turn.
                    .25f * std::max(0.f, plan.duration - needs) - (plan.behindLine ? .22f : 0.f);
        if (plan.cost < best.cost - 1e-5f)
          best = plan;
      }
  }
  if (best.cost > 9999.f) {  // he is on top of the passer: a short ball in front of both
    best.target = receiver.position.Get2D() + heading * 5.f;
    best.duration = 1.f;
    best.speed = 8.f;
    best.cost = 1.f;
  }
  return best;
}
inline float MobileThroughCone(float stick) {
  // Half-angle: a soft thumb gets 50 degrees, a definite direction 40 degrees.
  return (50.f - 10.f * std::clamp(stick, 0.f, 1.f)) * .01745329252f;
}
// Lower is better. angle: between the thumb and the man or the space he is sent into, whichever the
// thumb is nearer to - one may point at either.
inline float MobileThroughScore(float angle, float distance, float charge, float planCost,
                                bool offside) {
  const float hold = MobileThroughHold(charge);
  const float desired = 13.f + 20.f * hold;
  // A tap does not care about the distance up to 22 m, holding the button asks for the far man.
  const float off = std::max(0.f, std::fabs(distance - desired) - 9.f * (1.f - hold));
  // 2027.62: and a man who stands nearer than asked costs more the longer it is held.
  const float weight = distance < desired ? .035f + .045f * hold : .035f;
  return 1.5f * angle + weight * off + .50f * std::clamp(planCost, -.3f, 4.f) +
         (offside ? .9f : 0.f);
}
inline int SelectMobileThroughReceiver(const Vector3& origin, const Vector3& intent, float stick,
                                       float charge, int side,
                                       const std::vector<MobilePassRunner>& teammates,
                                       const std::vector<MobilePassRunner>& opponents,
                                       float wetness = 0.f, bool lofted = false) {
  const Vector3 direction = intent.Get2D().GetNormalized(Vector3(float(-side), 0, 0));
  const float cone = MobileThroughCone(stick);
  // Nobody where the thumb points: twice as wide, rather than a dead button.
  for (float width : {cone, std::min(cone * 2.f, 1.45f)}) {
    int best = -1;
    float cost = 10000;
    for (int i = 0; i < int(teammates.size()); ++i) {
      const auto& mate = teammates[i];
      if (mate.goalkeeper)
        continue;
      const Vector3 offset = (mate.position - origin).Get2D();
      const float distance = offset.GetLength();
      if (distance < 1.f || distance > 55.f)
        continue;
      const float toHim = std::fabs(offset.GetAngle2D(direction));
      if (toHim > width + .5f)
        continue;
      const auto plan =
          PlanMobileThroughPass(origin, mate, side, charge, opponents, wetness, lofted);
      const float angle =
          std::min(toHim, std::fabs((plan.target - origin).Get2D().GetAngle2D(direction)) + .06f);
      if (angle > width)
        continue;
      const float score = MobileThroughScore(angle, distance, charge, plan.cost,
                                             MobileThroughOffside(origin, mate, side, opponents));
      if (score < cost - 1e-5f ||
          (std::fabs(score - cost) <= 1e-5f && best >= 0 && mate.id < teammates[best].id)) {
        cost = score;
        best = i;
      }
    }
    if (best >= 0)
      return best;
  }
  return -1;  // everybody is behind him: the caller plays an ordinary pass
}
// How the man it is meant for runs onto it: to the first point of the ball's real way where he can
// be in time and the ball is no longer much faster than he is. ballAt(ms) is the predicted ball.
struct ThroughRun {
  bool active = false;
  Vector3 direction;
  float velocity = 0.f;
};
template <class BallAt>
inline ThroughRun RunOntoTheBall(const Vector3& position, const Vector3& velocity, float topSpeed,
                                 BallAt ballAt, const Vector3& meeting) {
  ThroughRun run;
  Vector3 goal = ballAt(2900).Get2D();
  float when = 2.9f, best = 1e9f;
  for (int ms = 100; ms < 2900; ms += 100) {
    const Vector3 at = ballAt(ms), next = ballAt(ms + 50);
    if (at.coords[2] > 1.1f)
      continue;
    const float t = float(ms) * .001f;
    if (RunnerTime(position, velocity, topSpeed, at, 0.f) > t + .04f)
      continue;
    // His pace when they meet, from the pace he has now; the ball may be a little faster.
    const Vector3 way = (at - position).Get2D();
    const float along =
        std::clamp(velocity.Get2D().GetDotProduct(way.GetNormalized(Vector3(0))), 0.f, topSpeed);
    const float his = std::max(4.5f, topSpeed - (topSpeed - along) * std::exp(-t / ThroughTau));
    const float tooFast = std::max(0.f, (next - at).Get2D().GetLength() / .05f - his - 2.f) *
                          std::min(1.f, way.GetLength());
    // The place the ball was played to stays the place, unless another one is clearly better: a man
    // who weighs it anew at every step comes back to the ball instead of running on.
    const float cost = t + tooFast * .5f + (at - meeting).Get2D().GetLength() * .35f;
    if (cost < best) {
      best = cost;
      goal = at.Get2D();
      when = t;
    }
  }
  const Vector3 way = (goal - position).Get2D();
  const float distance = way.GetLength();
  if (distance < .35f)
    return run;
  run.active = true;
  run.direction = way / distance;
  // At a sprint; he eases off only when he would be there well before the ball.
  const float early = when - RunnerTime(position, velocity, topSpeed, goal, 0.f);
  const float ease = std::clamp((early - .15f) / .35f, 0.f, 1.f);
  run.velocity = topSpeed + (std::clamp(distance / when, 4.4f, topSpeed) - topSpeed) * ease;
  return run;
}
}  // namespace ufg
