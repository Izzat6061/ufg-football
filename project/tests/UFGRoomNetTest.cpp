// UFG_MODIFIED_NOTICE: 2027.23 room network: compact pose frames, adaptive playout buffer, guest
// input heartbeat - checked on a simulated phone hotspot (latency, jitter, bursts, a stall).
#include "mobile_room.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
using namespace ufg::room;

static Frame MakeFrame(std::uint32_t seq, std::uint32_t stamp, float t) {
  Frame f;
  f.sequence = seq;
  f.stamp = stamp;
  f.actual = 1000 + seq * 33;
  f.clock = seq * 33;
  for (int side = 0; side < 3; side++)
    for (int i = 0; i < (side < 2 ? 11 : 3); i++) {
      Actor a;
      a.side = side;
      a.id = i;
      a.nodes[0].p = {float(i * 5 - 25) + t * 3.f, float(side * 20 - 20), 0};
      for (size_t k = 1; k < a.nodes.size(); k++) {
        a.nodes[k].p = {.1f * k, -.03f * k, .9f - .06f * k};
        const float ang = .4f * std::sin(t * 6 + k);
        a.nodes[k].q = {std::sin(ang / 2) * .6f, 0, std::sin(ang / 2) * .8f, std::cos(ang / 2)};
      }
      f.actors.push_back(a);
    }
  return f;
}

int main() {
  // 1. Compact frame: half the bytes, bone pose within a millimetre / 0.0002 of a quaternion.
  {
    Frame f = MakeFrame(7, 1234, .5f), back;
    auto bytes = EncodeFrame(f);
    std::printf("frame bytes %zu (25 actors)\n", bytes.size());
    assert(bytes.size() < 6000);  // was ~10 200 in build 31
    assert(DecodeFrame(bytes, back) && back.actors.size() == f.actors.size());
    float dp = 0, dq = 0;
    for (size_t i = 0; i < f.actors.size(); i++)
      for (size_t k = 0; k < f.actors[i].nodes.size(); k++)
        for (int c = 0; c < 4; c++) {
          if (c < 3)
            dp = std::max(dp, std::fabs(f.actors[i].nodes[k].p[c] - back.actors[i].nodes[k].p[c]));
          const float s = f.actors[i].nodes[k].q[3] < 0 ? -1.f : 1.f;
          dq = std::max(dq, std::fabs(f.actors[i].nodes[k].q[c] * s - back.actors[i].nodes[k].q[c]));
        }
    std::printf("max position error %.5f m, quaternion %.6f\n", dp, dq);
    assert(dp <= .0006f && dq < .0002f);
    assert(back.actors[3].nodes[0].p[0] == f.actors[3].nodes[0].p[0]);  // world root stays float
    // A bone farther than 32 m (never in the game) falls back to the float encoding.
    f.actors[2].nodes[5].p[0] = 40;
    assert(DecodeFrame(EncodeFrame(f), back) && back.actors[2].nodes[5].p[0] == 40);
    for (size_t cut = 0; cut < bytes.size(); cut += 13) {
      auto truncated = bytes;
      truncated.resize(cut);
      assert(!DecodeFrame(truncated, back));
    }
  }
  // 2. Playout on a phone hotspot: 30 Hz frames, 15-35 ms transit, 0-90 ms jitter, bursts and a
  // 400 ms stall. Count display frames (60 Hz) that froze on the last pose, and time jumps.
  {
    std::mt19937 rng(11);
    std::uniform_real_distribution<float> jitter(0, 1);
    Timeline line;
    struct Arrival {
      std::uint32_t at;
      Frame f;
    };
    std::vector<Arrival> net;
    const std::uint32_t hostStart = 50000, localStart = 900000;
    for (std::uint32_t s = 1; s <= 900; s++) {  // 30 s
      const std::uint32_t stamp = hostStart + s * 33;
      float transit = 15 + 20 * jitter(rng);
      if (jitter(rng) < .15f)
        transit += 90 * jitter(rng);  // Wi-Fi bursts
      if (s >= 400 && s < 412)
        transit += 400 - (s - 400) * 33;  // a stall: 12 frames arrive together
      // TCP keeps order: a late packet holds back the ones behind it (head-of-line blocking).
      std::uint32_t at = localStart + std::uint32_t(s * 33 + transit);
      if (!net.empty())
        at = std::max(at, net.back().at);
      net.push_back({at, MakeFrame(s, stamp, s * .033f)});
    }
    size_t next = 0;
    int frozen = 0, stalled = 0, samples = 0, backwards = 0;
    float lastTime = -1, maxDelay = 0, delayAt25s = 0;
    for (std::uint32_t now = localStart; now < localStart + 30500; now += 16) {
      while (next < net.size() && net[next].at <= now)
        line.Push(net[next].f, net[next].at), next++;
      Frame a, b;
      float blend;
      if (!line.Sample(now, a, b, blend))
        continue;
      samples++;
      const float t = a.sequence + (float(b.sequence) - a.sequence) * blend;
      const bool stall = now > localStart + 400 * 33 && now < localStart + 412 * 33 + 600;
      if (now > localStart + 2000 && now < localStart + 29500) {  // settled, frames still coming
        if (a.sequence == b.sequence && blend == 0 && t == lastTime)
          (stall ? stalled : frozen)++, (getenv("NETDBG") && !stall ? std::printf("frozen at %u ms delay %.0f\n", now - localStart, line.Delay()) : 0);
        if (t < lastTime - 1e-3f)
          backwards++;
      }
      lastTime = t;
      maxDelay = std::max(maxDelay, line.Delay());
      if (now - localStart >= 25000 && delayAt25s == 0)
        delayAt25s = line.Delay();
    }
    std::printf("samples %d frozen %d (%.2f%%) + %d in the 400 ms stall, backwards %d, delay max "
                "%.0f ms, at 25 s %.0f ms\n",
                samples, frozen, 100.f * frozen / samples, stalled, backwards, maxDelay, delayAt25s);
    assert(backwards == 0);
    assert(frozen < samples / 100);  // < 1 % of display frames repeat a pose outside the stall
    assert(maxDelay <= Timeline::MaxDelay + .01f && delayAt25s >= Timeline::MinDelay);
    // The old fixed buffer on the same network: anchored to a fast first frame it starved.
    Timeline fixed;  // emulate by a constant delay from the first arrival
    int starved = 0;
    std::uint32_t origin = net[0].at, originStamp = hostStart + 33;
    size_t k = 0;
    for (std::uint32_t now = localStart; now < localStart + 30500; now += 16) {
      while (k < net.size() && net[k].at <= now)
        k++;
      if (!k)
        continue;
      const std::uint32_t want = now - origin > 70 ? now - origin - 70 + originStamp : originStamp;
      std::uint32_t newest = 0;
      for (size_t j = 0; j < k; j++)
        newest = std::max(newest, net[j].f.stamp);
      if (now > localStart + 2000 && newest < want)
        starved++;
    }
    std::printf("old fixed 70 ms buffer on the same network: %d starved frames (%.1f%%)\n", starved,
                100.f * starved / samples);
    assert(starved > frozen * 5);
  }
  // 3. Guest heartbeat: a finger held still sends no touch events; the input repeats every 50 ms,
  // and the host waits 400 ms before releasing the stick.
  {
    Begin(2);
    inMatch = true;
    connected = true;
    QueueLocalInput({.7f, .2f, 0, 0, true});
    assert(!Poll().empty());
    KeepInputAlive();
    assert(Poll().empty());  // just sent
    lastLocalInputAt = Now() - 60;
    KeepInputAlive();
    auto b = Poll();
    std::vector<Input> in;
    assert(!b.empty() && b[0] == Inputs && DecodeInputs(Bytes(b.begin() + 1, b.end()), in) &&
           in.size() == 1 && in[0].x > .69f && in[0].playing);
    QueueLocalInput({0, 0, 0, 0, false});  // menus: nothing to repeat
    Poll();
    lastLocalInputAt = Now() - 60;
    KeepInputAlive();
    assert(Poll().empty());
    Begin(1);
    inMatch = true;
    connected = true;
    Receive(Inputs, EncodeInputs({{.5f, 0, 0, 0, true}}));
    remoteInputAt = Now() - 300;  // a hotspot hiccup: still held
    auto r = DrainRemoteInput();
    assert(r.size() == 1 && r[0].playing);
    remoteInputAt = Now() - 450;  // the guest is really gone: release
    r = DrainRemoteInput();
    assert(r.size() == 1 && !r[0].playing);
    Close();
  }
  // 4. 2027.25: a personal club may hold 50 players (a 40-man database squad plus purchases);
  // the room roster must travel, a 51st is still refused.
  {
    Roster r;
    r.team = 7;
    for (int i = 0; i < 50; i++) {
      r.ids.push_back(100 + i);
      r.sources.push_back(i % 2 ? "EA_" + std::to_string(200000 + i) : "");
    }
    Roster back;
    assert(r.valid() && DecodeRoster(EncodeRoster(r), back) && back.ids == r.ids);
    r.ids.push_back(999);
    r.sources.push_back("");
    assert(!r.valid() && !DecodeRoster(EncodeRoster(r), back));
  }
  std::puts("PASS room net: compact frames, adaptive playout on a jittery hotspot, guest input heartbeat");
}
