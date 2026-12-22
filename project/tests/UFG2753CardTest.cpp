// UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-21; see MODIFICATIONS.md and NOTICE-UFG.md.
// 2027.53 cards: the sequence from the decision to the end of the clip (onthepitch/cardsequence.hpp).
#undef NDEBUG
#include "onthepitch/cardsequence.hpp"
#include <cassert>
#include <cstdio>
using ufg::CardPhase;
using ufg::CardSequence;
namespace {
struct Result {
  unsigned long arrived = 0, shown = 0, announced = 0, done = 0, prepareAt = 0;
  unsigned long yellowFrames = 0, redFrames = 0;
  bool yellowBeforeRed = true, cardWithoutClip = false;
};
// The referee as the engine moves him: walks up, turns, plays the clip for as long as it is asked.
Result Run(bool red, bool second, float distance, bool clipWorks = true, bool canWalk = true) {
  CardSequence c;
  Result r;
  const unsigned long begin = 50000;
  unsigned long clipUntil = 0, prepare = begin + 10;  // the trap: the restart is due at once
  c.Start(7, red, second, begin);
  assert(c.Active() && c.offenderID == 7 && c.startedAt_ms == begin && !c.CardInHand(begin));
  for (unsigned long now = begin; now < begin + 40000; now += 10) {
    if (!c.Arrived() && canWalk && distance > CardSequence::kStopDistance)
      distance -= .06f;
    if (clipWorks && c.WantsClip(now) && now >= clipUntil)
      clipUntil = now + CardSequence::kClip_ms;
    c.Update(now, distance, c.Arrived() ? 1.f : .5f, now < clipUntil);
    prepare = c.HoldRestart(prepare, now);
    assert(!c.Active() || prepare > now);  // nothing can cut the card
    if (c.Arrived() && !r.arrived)
      r.arrived = now;
    if (c.phase == CardPhase::Showing && !r.shown)
      r.shown = now;
    const int card = c.CardInHand(now);
    r.yellowFrames += card == 1;
    r.redFrames += card == 2;
    if (card == 1 && r.redFrames)
      r.yellowBeforeRed = false;
    if (card && clipWorks && now >= clipUntil + 30)
      r.cardWithoutClip = true;
    if (c.TakeAnnouncement(now)) {
      assert(!r.announced);
      r.announced = now;
    }
    if (c.phase == CardPhase::Done && !r.done) {
      r.done = now;
      assert(!c.Active() && !c.CardInHand(now));
    }
    if (!r.prepareAt && now >= prepare)
      r.prepareAt = now;
  }
  assert(r.arrived && r.shown && r.done && r.announced && r.prepareAt);
  // The clip ran to its end, then a pause; the players are placed only after that.
  const unsigned long clips = CardSequence::kClip_ms * (second && !red ? 2 : 1);
  assert(r.done >= r.shown + clips + 300 && r.done <= r.shown + clips + 500);
  assert(r.prepareAt >= r.done);
  assert(!r.cardWithoutClip);
  return r;
}
}  // namespace
int main() {
  const auto yellow = Run(false, false, 12.f);
  assert(yellow.yellowFrames && !yellow.redFrames);
  assert(yellow.announced == yellow.shown + CardSequence::kRaised_ms);  // with the raise
  const auto red = Run(true, false, 12.f);
  assert(red.redFrames && !red.yellowFrames);
  const auto second = Run(false, true, 12.f);
  assert(second.yellowFrames && second.redFrames && second.yellowBeforeRed);
  assert(second.announced == second.shown + CardSequence::kClip_ms + CardSequence::kRaised_ms);
  // A straight red for a man already booked is one red card, not two cards.
  const auto both = Run(true, true, 5.f);
  assert(!both.yellowFrames && both.redFrames);
  // Close by, unreachable, and without the clip: it always ends.
  assert(Run(false, false, 1.f).arrived == 50000);
  assert(Run(false, false, 60.f, true, false).arrived == 50000 + CardSequence::kApproachLimit_ms);
  assert(Run(false, false, 3.f, false).shown);
  // Nothing pending: the restart is not touched. A cancelled one releases it and shows no card.
  CardSequence c;
  assert(!c.Active() && c.HoldRestart(123, 9000) == 123 && !c.TakeAnnouncement(9000));
  c.Start(3, false, false, 1000);
  assert(c.HoldRestart(1500, 1200) == 2200 && c.HoldRestart(9000, 1200) == 9000);
  c.Finish();
  assert(!c.Active() && !c.CardInHand(1300) && c.HoldRestart(1500, 1300) == 1500);
  std::puts("PASS cards: yellow, red, second yellow then red; never cut off, banner with the raise");
}
