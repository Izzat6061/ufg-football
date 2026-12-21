// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <deque>
#include <set>
#include <string>
#include <vector>
namespace ufg::room {
// 2027.23: build 32 - compact pose frames (half the bytes) and an adaptive playout buffer.
// 2027.25: build 33 - squads up to 50 (an older build would refuse a 41-50 man roster).
constexpr std::uint32_t Build = 33, Protocol = 1;
constexpr size_t MaxRoster = 50;
using Bytes = std::vector<std::uint8_t>;
struct Writer {
  Bytes data;
  void u32(std::uint32_t n) {
    for (int i = 0; i < 4; i++)
      data.push_back(std::uint8_t(n >> (8 * i)));
  }
  void real(float f) {
    std::uint32_t n;
    std::memcpy(&n, &f, 4);
    u32(n);
  }
  void text(const std::string& s) {
    u32(s.size());
    data.insert(data.end(), s.begin(), s.end());
  }
  void i16(int n) {
    const auto v = std::uint16_t(std::int16_t(std::clamp(n, -32767, 32767)));
    data.push_back(std::uint8_t(v));
    data.push_back(std::uint8_t(v >> 8));
  }
};
struct Reader {
  const Bytes& data;
  size_t p = 0;
  bool ok = true;
  std::uint32_t u32() {
    if (p + 4 > data.size()) {
      ok = false;
      return 0;
    }
    std::uint32_t n = 0;
    for (int i = 0; i < 4; i++)
      n |= std::uint32_t(data[p++]) << (i * 8);
    return n;
  }
  float real() {
    const auto n = u32();
    float f;
    std::memcpy(&f, &n, 4);
    if (!std::isfinite(f))
      ok = false;
    return f;
  }
  int i16() {
    if (p + 2 > data.size()) {
      ok = false;
      return 0;
    }
    const auto v = std::uint16_t(data[p] | (std::uint16_t(data[p + 1]) << 8));
    p += 2;
    return std::int16_t(v);
  }
  bool done() { return ok && p == data.size(); }
};
struct Roster {
  int team = 0;
  std::vector<int> ids;
  std::vector<std::string> sources;
  bool valid() const {
    std::set<int> unique(ids.begin(), ids.end());
    return team > 0 && team < 10000000 && ids.size() >= 11 && ids.size() <= MaxRoster &&
           (sources.empty() || sources.size() == ids.size()) && unique.size() == ids.size() &&
           *unique.begin() > 0 && *unique.rbegin() < 10000000;
  }
};
inline Bytes EncodeRoster(const Roster& roster) {
  Writer w;
  w.u32(0x31434c55);
  w.u32(Build);
  w.u32(roster.team);
  w.u32(roster.ids.size());
  for (size_t i = 0; i < roster.ids.size(); i++) {
    w.u32(roster.ids[i]);
    w.text(roster.sources.empty() ? "" : roster.sources[i]);
  }
  return w.data;
}
inline bool DecodeRoster(const Bytes& bytes, Roster& out) {
  if (bytes.size() > 4096)
    return false;
  Reader r{bytes};
  if (r.u32() != 0x31434c55 || r.u32() != Build)
    return false;
  Roster p;
  p.team = r.u32();
  const auto n = r.u32();
  if (n < 11 || n > MaxRoster)
    return false;
  for (unsigned i = 0; i < n; i++) {
    p.ids.push_back(r.u32());
    auto length = r.u32();
    if (length > 64 || r.p + length > bytes.size())
      return false;
    std::string key;
    for (unsigned j = 0; j < length; j++) {
      char c = bytes[r.p++];
      if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            c == '_' || c == '-'))
        return false;
      key += c;
    }
    p.sources.push_back(key);
  }
  if (!r.done() || !p.valid())
    return false;
  out = std::move(p);
  return true;
}
struct Transform {
  std::array<float, 3> p{};
  std::array<float, 4> q{0, 0, 0, 1};
};
inline void WriteTransform(Writer& w, const Transform& t) {
  for (float f : t.p)
    w.real(f);
  for (float f : t.q)
    w.real(f);
}
// 2027.23: the 13 bone nodes of an actor carry small local offsets: millimetres and a 16-bit
// quaternion (14 bytes instead of 28). World positions (actor root, ball, camera) stay float.
inline bool CompactFits(const Transform& t) {
  for (float f : t.p)
    if (!(std::fabs(f) < 32.f))
      return false;
  return true;
}
inline void WriteCompact(Writer& w, const Transform& t) {
  for (float f : t.p)
    w.i16(int(std::lround(f * 1000.f)));
  float n = 0;
  for (float f : t.q)
    n += f * f;
  n = n > 0 ? 1.f / std::sqrt(n) : 1.f;
  const float sign = t.q[3] < 0 ? -1.f : 1.f;  // q and -q are the same rotation
  for (float f : t.q)
    w.i16(int(std::lround(f * n * sign * 32767.f)));
}
inline Transform ReadCompact(Reader& r) {
  Transform t;
  for (auto& f : t.p)
    f = r.i16() / 1000.f;
  float n = 0;
  for (auto& f : t.q) {
    f = r.i16() / 32767.f;
    n += f * f;
  }
  if (n < .9f || n > 1.1f)
    r.ok = false;
  else
    for (auto& f : t.q)
      f /= std::sqrt(n);
  return t;
}
inline Transform ReadTransform(Reader& r) {
  Transform t;
  for (auto& f : t.p) {
    f = r.real();
    if (std::fabs(f) > 2000)
      r.ok = false;
  }
  float n = 0;
  for (auto& f : t.q) {
    f = r.real();
    n += f * f;
  }
  if (n < .9f || n > 1.1f)
    r.ok = false;
  return t;
}
struct Actor {
  int side = 0, id = 0;
  bool hidden = false, active = true;
  std::array<Transform, 14> nodes;
};
struct Frame {
  std::uint32_t sequence = 0, stamp = 0, actual = 0, clock = 0;
  int home = 0, away = 0, guestSelected = 0, guestContext = 0;
  float guestPower = 0;
  Transform camera, cameraNode, ball;
  float fov = 28, nearCap = .35f, farCap = 220;
  std::vector<Actor> actors;
};
inline Bytes EncodeFrame(const Frame& f) {
  Writer w;
  w.data.reserve(6000);
  w.u32(0x31465255);
  w.u32(Build);
  for (auto n :
       {f.sequence, f.stamp, f.actual, f.clock, std::uint32_t(f.home), std::uint32_t(f.away),
        std::uint32_t(f.guestSelected), std::uint32_t(f.guestContext)})
    w.u32(n);
  w.real(f.guestPower);
  WriteTransform(w, f.camera);
  WriteTransform(w, f.cameraNode);
  WriteTransform(w, f.ball);
  w.real(f.fov);
  w.real(f.nearCap);
  w.real(f.farCap);
  bool compact = true;
  for (const auto& a : f.actors)
    for (size_t i = 1; i < a.nodes.size(); i++)
      compact = compact && CompactFits(a.nodes[i]);
  w.u32(f.actors.size() | (compact ? 0x100u : 0u));
  for (const auto& a : f.actors) {
    w.u32(a.side);
    w.u32(a.id);
    w.u32((a.hidden ? 1 : 0) | (a.active ? 0 : 2));
    WriteTransform(w, a.nodes[0]);
    for (size_t i = 1; i < a.nodes.size(); i++)
      compact ? WriteCompact(w, a.nodes[i]) : WriteTransform(w, a.nodes[i]);
  }
  return w.data;
}
inline bool DecodeFrame(const Bytes& bytes, Frame& out) {
  if (bytes.size() > 16384)
    return false;
  Reader r{bytes};
  if (r.u32() != 0x31465255 || r.u32() != Build)
    return false;
  Frame f;
  f.sequence = r.u32();
  f.stamp = r.u32();
  f.actual = r.u32();
  f.clock = r.u32();
  f.home = r.u32();
  f.away = r.u32();
  f.guestSelected = r.u32();
  f.guestContext = r.u32();
  f.guestPower = r.real();
  if (f.actual > 86400000 || f.clock > 14400000 || f.home < 0 || f.home > 999 || f.away < 0 ||
      f.away > 999 || f.guestSelected < 0 || f.guestSelected >= 10000000 || f.guestContext < 0 ||
      f.guestContext > 7 || f.guestPower < 0 || f.guestPower > 1)
    return false;
  f.camera = ReadTransform(r);
  f.cameraNode = ReadTransform(r);
  f.ball = ReadTransform(r);
  f.fov = r.real();
  f.nearCap = r.real();
  f.farCap = r.real();
  if (f.fov < 1 || f.fov > 110 || f.nearCap < .01f || f.nearCap > 300 || f.nearCap >= f.farCap ||
      f.farCap < 20 || f.farCap > 2000)
    return false;
  const unsigned head = r.u32(), n = head & 0xff;
  const bool compact = (head & 0x100u) != 0;
  if (n > 25 || n < 22 || (head & ~0x1ffu) != 0)
    return false;
  std::set<std::pair<int, int>> seen;
  for (unsigned i = 0; i < n; i++) {
    Actor a;
    a.side = r.u32();
    a.id = r.u32();
    const auto hidden = r.u32();
    a.hidden = (hidden & 1) != 0;
    a.active = (hidden & 2) == 0;
    if (a.side < 0 || a.side > 2 || a.id < 0 || a.id >= 10000000 || hidden > 3 ||
        !seen.insert({a.side, a.id}).second)
      return false;
    a.nodes[0] = ReadTransform(r);
    for (size_t k = 1; k < a.nodes.size(); k++)
      a.nodes[k] = compact ? ReadCompact(r) : ReadTransform(r);
    f.actors.push_back(a);
  }
  if (!r.done())
    return false;
  out = std::move(f);
  return true;
}
struct Input {
  float x = 0, y = 0, charge = 0;
  std::uint32_t mask = 0;
  bool playing = false;
};
inline Bytes EncodeInputs(const std::vector<Input>& inputs) {
  Writer w;
  w.u32(inputs.size());
  for (const auto& s : inputs) {
    w.real(s.x);
    w.real(s.y);
    w.real(s.charge);
    w.u32(s.mask);
    w.u32(s.playing);
  }
  return w.data;
}
inline bool DecodeInputs(const Bytes& bytes, std::vector<Input>& out) {
  Reader r{bytes};
  unsigned n = r.u32();
  if (n > 128)
    return false;
  std::vector<Input> result;
  for (unsigned i = 0; i < n; i++) {
    Input s;
    s.x = r.real();
    s.y = r.real();
    s.charge = r.real();
    s.mask = r.u32();
    auto playing = r.u32();
    s.playing = playing != 0;
    if (std::fabs(s.x) > 1.001f || std::fabs(s.y) > 1.001f || s.charge < 0 || s.charge > 1 ||
        s.mask > 65535 || playing > 1)
      return false;
    result.push_back(s);
  }
  if (!r.done())
    return false;
  out = std::move(result);
  return true;
}
// Render one authoritative timeline at the display cadence. The simulation is never re-run on
// the guest; network jitter is absorbed by a playout buffer.
// 2027.23: the buffer adapts. The old one was a fixed 70 ms after the FIRST frame's arrival: a
// first frame that happened to arrive fast made every later one "late", so the guest froze on the
// last pose and then jumped (the room "lagged" on ordinary phone hotspots). Now:
//  * base  - the fastest transit (arrival - host stamp) of the last ~3 s of frames (follows
//            clock drift and route changes both ways);
//  * jitter- the 97th percentile of transit above that base in the same window (Wi-Fi bursts);
//  * delay - jitter + 20 ms margin, 45..250 ms; it grows at once and shrinks at 5 % of real
//            time (no visible time jump either way).
class Timeline {
  struct Timed {
    Frame frame;
    std::uint32_t relative = 0;
  };
  std::deque<Timed> frames;
  std::deque<float> transit;  // lateness of the last Window frames
  std::uint32_t originStamp = 0, originLocal = 0, lastSample = 0;
  float base = 0, delay = 70, target = 70, offset = 70;  // offset = smoothed base + delay
  bool started = false, sampled = false;

public:
  static constexpr float MinDelay = 45, MaxDelay = 250, Margin = 20;
  static constexpr size_t Window = 96;  // ~3 s at 30 Hz
  void Clear() {
    frames.clear();
    transit.clear();
    started = sampled = false;
    base = 0;
    delay = target = offset = 70;
  }
  float Delay() const { return delay; }
  bool Push(Frame frame, std::uint32_t now) {
    if (!frames.empty() && std::int32_t(frame.sequence - frames.back().frame.sequence) <= 0)
      return false;
    if (!started) {
      originStamp = frame.stamp;
      originLocal = now;
      started = true;
    }
    auto relative = std::uint32_t(frame.stamp - originStamp);
    if (!frames.empty() && relative < frames.back().relative)
      return false;
    transit.push_back(float(std::int32_t(std::uint32_t(now - originLocal) - relative)));
    while (transit.size() > Window)
      transit.pop_front();
    std::vector<float> sorted(transit.begin(), transit.end());
    std::sort(sorted.begin(), sorted.end());
    base = sorted.front();
    const float high = sorted[std::min(sorted.size() - 1, size_t(sorted.size() * .97f))];
    target = std::clamp(high - base + Margin, MinDelay, MaxDelay);
    frames.push_back({std::move(frame), relative});
    while (frames.size() > 24)
      frames.pop_front();
    return true;
  }
  bool Sample(std::uint32_t now, Frame& before, Frame& after, float& blend) {
    if (frames.empty())
      return false;
    const float dt = sampled ? std::min(float(std::uint32_t(now - lastSample)), 100.f) : 0.f;
    lastSample = now;
    sampled = true;
    // The playout offset (base + delay) grows fast - a stall must not freeze the picture - and
    // shrinks at 5 % of real time, so neither a new base nor a new delay jerks the time back.
    const float want = base + target;
    offset += want > offset ? std::min(want - offset, dt * .5f) : std::max(want - offset, -dt * .05f);
    if (!sampled || dt == 0)
      offset = std::max(offset, want);
    delay = offset - base;
    const float at = float(std::uint32_t(now - originLocal)) - offset;
    const std::uint32_t when = at > 0 ? std::uint32_t(at) : 0;
    auto next = frames.begin();
    while (next != frames.end() && next->relative < when)
      ++next;
    if (next == frames.end()) {
      before = after = frames.back().frame;
      blend = 0;
      return true;
    }
    auto previous = next;
    if (previous != frames.begin())
      --previous;
    before = previous->frame;
    after = next->frame;
    blend = previous == next
                ? 0
                : std::clamp((at - float(previous->relative)) /
                                 float(next->relative - previous->relative),
                             0.f, 1.f);
    return true;
  }
};
}
