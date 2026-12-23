// UFG_MODIFIED_NOTICE: The sliding tackle for UFG Football Android, 2026-12-23; see NOTICE-UFG.md.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "../base/math/vector3.hpp"
// 2027.60 the sliding tackle. Until now it went exactly where the stick pointed, its leg passed
// through the ball (it never won one in the test runs) and a tap during a step was lost.
//  * a tap goes off as soon as his step allows it;
//  * he slides to where the ball will be when his boot gets there: the thumb gives the way, the help
//    turns it by some 40 degrees at most, and a stick that points elsewhere is obeyed;
//  * the shin and the boot play the ball they really meet (Humanoid::PlaySlideContact);
//  * the button lights up while a slide reaches the ball and does not go through the man.
namespace ufg {
using blunted::Vector3;
struct SlideConfig {
  int wait_ms = 420;          // a tap waits so long for the end of a step
  int beaten_ms = 900;        // the dribbler needs so long to get round the man on the ground
  int longest_ms = 560;       // later than this his boot has stopped
  float leg = 1.05f;          // m from his hips to the boot, stretched out
  float steer = 1.0f;         // m: on the way down he can still move so far to meet the ball
  float misjudged = 1.7f;     // m: further off than this he slides past it
  float slowest = 3.4f;       // m/s of a slide from standing
  float help = .72f;          // rad: how far the help may turn the way of the thumb
  float ownWay = 1.45f;       // rad: thumb this far from the ball: he wants to slide elsewhere
  float ballHeight = .55f;    // m
  float boot = .40f;          // m: ball centre to the line of the shin
  float manWidth = .42f;      // m: a line this close to the man goes through him
  float cleanTurn = 1.05f;    // rad: at a run he cannot slide further to a side than this
  int firstFrame = 7, lastFrame = 46;  // of the clip: the leg is out
};
inline const SlideConfig Slide;
// How far the boot is ahead of him in this frame of the slide, and how far he has slid (he keeps his
// pace for a fifth of a second, then the grass takes it).
inline float SlideLead(int frame, const SlideConfig& c = Slide) {
  const float t = std::clamp((frame - 3) / 14.f, 0.f, 1.f);
  return .35f + (c.leg - .35f) * t * t * (3.f - 2.f * t);
}
inline float SlideRun(float speed, float seconds) {
  const float late = std::max(0.f, seconds - .22f);
  return speed * (seconds - .95f * late * late);
}

struct SlideInput {
  Vector3 man, manVelocity, facing;
  Vector3 stick;  // zero: the thumb rests
  Vector3 ball, ballVelocity;
  bool carried = false;  // at the feet of an opponent: it moves with him
  Vector3 carrier, carrierVelocity;
};
struct SlideRead {
  Vector3 way;         // where he slides
  bool reach = false;  // the boot can get to the ball
  bool clean = false;  // and gets there before it gets to the man
  int at_ms = 0;
};
inline SlideRead ReadSlide(const SlideInput& in, const SlideConfig& c = Slide) {
  SlideRead out;
  const Vector3 self = in.man.Get2D(), run = in.manVelocity.Get2D();
  const Vector3 facing = in.facing.Get2D().GetNormalized(Vector3(1, 0, 0));
  const Vector3 stick = in.stick.Get2D();
  const bool thumb = stick.GetLength() > .15f;
  out.way = thumb ? stick.GetNormalized(facing) : facing;
  const Vector3 drift = in.carried ? in.carrierVelocity.Get2D() : in.ballVelocity.Get2D();
  const float speed = std::max(c.slowest, run.GetLength());
  Vector3 to = in.ball.Get2D() - self;
  for (int ms = 100; ms <= c.longest_ms; ms += 20) {
    const Vector3 then = in.ball.Get2D() + drift * (ms * .001f) - self;
    if (then.GetLength() <= SlideLead(ms / 10, c) + SlideRun(speed, ms * .001f)) {
      to = then;
      out.at_ms = ms;
      out.reach = in.ball.coords[2] < c.ballHeight;
      break;
    }
  }
  const Vector3 toBall = to.GetNormalized(out.way);
  const float off = toBall.GetAngle2D(out.way);
  if (out.reach && std::fabs(off) > c.ownWay && thumb)
    out.reach = false;
  if (out.reach)
    out.way = thumb ? out.way.GetRotated2D(std::clamp(off, -c.help, c.help)) : toBall;
  if (!out.reach || std::fabs(off) > c.help + .12f)
    return out;
  // Not at right angles to his own run, and not through the man.
  if (run.GetLength() > 4.f && std::fabs(toBall.GetAngle2D(run)) > c.cleanTurn)
    return out;
  out.clean = true;
  if (in.carried) {
    const Vector3 man = in.carrier.Get2D() + in.carrierVelocity.Get2D() * (out.at_ms * .001f) - self;
    const float along = man.GetDotProduct(toBall);
    const float side = (man - toBall * along).GetLength();
    if (along > 0.f && along < to.GetLength() - .12f && side < c.manWidth)
      out.clean = false;
  }
  return out;
}
// The path of the slide (one place per 10 ms, from where he began) bent to meet the ball: where his
// boot would pass closest, the gap is closed on the way there. Asked again while he slides (`now`,
// the frame he is in), because the dribbler moves the ball on. `steer`: the metres he may still
// move over, taken from it. Returns the gap that is left.
template <class Path>
inline float SteerSlide(Path& path, const Vector3& way, const Vector3& ball, const Vector3& drift, int now,
                        float& steer, const SlideConfig& c = Slide) {
  const int last = std::min(c.lastFrame - 4, int(path.size()) - 1);
  int at = -1;
  float best = 1e9f;
  Vector3 miss;
  for (int i = std::max(10, now + 3); i <= last; i++) {
    const Vector3 step = (path[i] - path[i - 1]).Get2D();
    const Vector3 boot =
        path[i].Get2D() + (step.GetLength() > .01f ? step.GetNormalized(way) : way) * SlideLead(i, c);
    const Vector3 gap = (ball + drift * ((i - now) * .01f)).Get2D() - boot;
    if (gap.GetLength() < best)
      best = gap.GetLength(), miss = gap, at = i;
  }
  if (at < 0 || best > c.misjudged || best < .05f)
    return best;
  // Not faster than a man on his side can shift: 4 m/s.
  const float most = std::min(steer, (at - now) * .04f);
  if (best > most)
    miss *= most / best;
  steer -= miss.GetLength();
  for (int i = now; i < int(path.size()); i++) {
    const float t = std::clamp((i - now) / float(at - now), 0.f, 1.f);
    path[i] += miss * (t * t * (3.f - 2.f * t));
  }
  return best - miss.GetLength();
}
// Where the ball goes. Clean: to a team-mate ahead (`mate`, zero: nobody), or just ahead of himself
// so that he gets up beside it; otherwise it runs off to a side. A ball that comes hard is blocked.
struct SlideStrike {
  Vector3 way, ballVelocity, mate;
  float speed = 5.f;   // of the sliding man
  float skill = .6f;   // 0 .. 1
  float luck = .5f;    // 0 .. 1, a random number
  float side = 1.f;    // away from the carrier: +1 left of the way, -1 right
};
inline Vector3 SlideBall(const SlideStrike& s) {
  const float pace = s.ballVelocity.Get2D().GetLength();
  if (pace > 11.f) {
    const Vector3 out = s.way * 3.f - s.ballVelocity.Get2D() * (.12f + .16f * s.luck);
    return out.GetRotated2D((s.luck - .5f) * 1.2f) + Vector3(0, 0, .8f + 2.2f * s.luck);
  }
  const bool clean = s.luck < .30f + .62f * std::clamp(s.skill, 0.f, 1.f);
  if (clean && s.mate.GetLength() > 1.f) {
    const float far = s.mate.GetLength();
    return s.mate.GetNormalized(s.way) * std::clamp(4.6f + far * .42f, 5.f, 11.f) + Vector3(0, 0, .15f);
  }
  if (clean)
    return s.way.GetRotated2D(s.side * .22f) * (1.9f + .22f * s.speed) + Vector3(0, 0, .1f);
  return s.way.GetRotated2D(s.side * (.35f + .7f * s.luck)) * (5.f + 3.f * s.luck) + Vector3(0, 0, .3f + .7f * s.luck);
}
// Distance of a point from the line a-b.
inline float ToLine(const Vector3& p, const Vector3& a, const Vector3& b) {
  const Vector3 d = b - a;
  const float n = d.GetDotProduct(d);
  const float t = n > 1e-6f ? std::clamp((p - a).GetDotProduct(d) / n, 0.f, 1.f) : 0.f;
  return (p - a - d * t).GetLength();
}
}  // namespace ufg
