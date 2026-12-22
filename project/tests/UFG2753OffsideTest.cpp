// UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-21; see MODIFICATIONS.md and NOTICE-UFG.md.
// 2027.53 offside: one snapshot per call, timing of the presentation, hand-held lens, flag cloth.
#undef NDEBUG
#include "onthepitch/linesmanflag.hpp"
#include "onthepitch/mobileoffside.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <thread>
namespace off = ufg::offside;
int main() {
  // A reader never sees the line of one call with the player, time or name of another.
  {
    std::atomic<bool> stop{false};
    std::atomic<int> seen{0};
    auto read = [&] {
      while (!stop) {
        const auto s = off::Current();
        if (!s.callTime_ms)
          continue;
        const float v = s.lineX;
        assert(s.attackerX == v + 1.f && s.attackerY == v + 2.f);
        assert(s.callTime_ms == (unsigned long)(v) + 1 && s.passTime_ms == s.callTime_ms + 5);
        assert(s.activeUntil_ms == s.callTime_ms + off::kLive_ms);
        assert(s.attackerName == std::string(40, char('a' + int(v) % 26)));
        ++seen;
      }
    };
    std::thread a(read), b(read);
    for (int round = 0; round < 60000 || (seen < 500 && round < 5000000); ++round) {
      const int i = round % 30000;
      off::Record(i + 1, i + 6, float(i), i + 1.f, i + 2.f, i % 2, i % 2 ? 1 : -1,
                  std::string(40, char('a' + i % 26)));
    }
    stop = true;
    a.join();
    b.join();
    assert(seen >= 500);
  }
  // Timing (2027.56): the assistant is on the screen for four to five seconds, his flag stays out
  // longer than that, and the free kick is not set up before the picture has left him.
  static_assert(off::kReplayDelay_ms - off::kFlagCutLatest_ms - off::kCutIn_ms >= 4000);
  static_assert(off::kReplayDelay_ms <= 5000 && off::kFlagUp_ms > off::kReplayDelay_ms);
  static_assert(off::kRestart_ms > off::kReplayDelay_ms && off::kLive_ms > off::kRestart_ms);
  // Where he points: his own side, the middle, the far side of the pitch - for both assistants.
  for (int side : {-1, 1}) {
    assert(off::SignalZone(side * 30.f, side, 36.f) == off::Zone::Near);
    assert(off::SignalZone(0.f, side, 36.f) == off::Zone::Middle);
    assert(off::SignalZone(side * 11.f, side, 36.f) == off::Zone::Middle);
    assert(off::SignalZone(-side * 20.f, side, 36.f) == off::Zone::Far);
  }
  off::Record(10000, 8800, 20.f, 21.4f, -3.f, 1, -1, "A");
  assert(off::replayDue_ms.load() == 10000 + off::kReplayDelay_ms);
  assert(std::fabs(off::Current().distanceM - 1.4f) < 1e-4f && off::Current().flagSide == -1);
  assert(off::Active(10000) && off::Active(10000 + off::kLive_ms - 1) && !off::Active(10000 + off::kLive_ms));
  // A clock that started again (a new match): the old call is not live (2027.52).
  assert(!off::Active(100) && !off::Active(0));
  // What Match::Match does.
  off::replayStage = 2;
  off::lineReveal = 1.f;
  off::Reset();
  assert(off::replayDue_ms == 0 && off::replayStage == 0 && off::lineReveal == 0.f);
  assert(!off::Active(10000) && off::Current().attackerName.empty() && !off::Current().callTime_ms);

  // The lens: whips in, overshoots once, is steady to within a couple of degrees after 180 ms and
  // never stands still.
  {
    assert(off::ShakeAt(0.f).yaw > .12f);
    float overshoot = 0.f;
    for (float t = 0.f; t < .18f; t += .005f)
      overshoot = std::min(overshoot, off::ShakeAt(t).yaw);
    assert(overshoot < -.005f && overshoot > -.06f);
    float moved = 0.f;
    auto before = off::ShakeAt(.2f);
    for (float t = .2f; t < 1.2f; t += .1f) {
      const auto s = off::ShakeAt(t);
      assert(std::fabs(s.yaw) < .035f && std::fabs(s.pitch) < .02f && std::fabs(s.roll) < .01f);
      assert(s.fov > 23.8f && s.fov < 26.3f);
      const float step = std::fabs(s.yaw - before.yaw) + std::fabs(s.pitch - before.pitch);
      assert(t < .25f || step > .0002f);
      moved += step;
      before = s;
    }
    assert(moved > .02f);
  }
  // The cloth: nailed to the stick, waves at the free edge, stronger at a run, never still.
  {
    using namespace ufg::flag;
    float still = 0.f, running = 0.f, change = 0.f;
    for (float t = 0.f; t < 4.f; t += .05f)
      for (float v = 0.f; v <= 1.f; v += .25f) {
        assert(std::fabs(Sample(0.f, v, t, 5.f).y) < 1e-5f);
        const float now = Sample(1.f, v, t, 0.f).y;
        still = std::max(still, std::fabs(now));
        change = std::max(change, std::fabs(now - Sample(1.f, v, t + .1f, 0.f).y));
        running = std::max(running, std::fabs(Sample(1.f, v, t, 6.f).y));
      }
    std::printf("free edge: %.1f cm standing, %.1f cm at 6 m/s, %.1f cm in 100 ms\n", still * 100,
                running * 100, change * 100);
    assert(still > .01f && still < .15f && running > still && running < .25f && change > .01f);
  }
  std::puts("PASS offside: whole snapshots, ~1.15 s to the replay, live lens and flag");
}
