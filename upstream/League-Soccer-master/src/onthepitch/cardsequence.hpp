// UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-21; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <algorithm>
// 2027.53: the showing of a card as one explicit sequence. It used to be inferred from the foul
// type and from how far the restart time lay ahead, so the referee broke off as soon as the clip
// began, a caution kept through an advantage was only written on the banner, and a second yellow
// never became a red. Pure logic on match time; the referee feeds it once per tick.
namespace ufg {
enum class CardPhase { None, Approaching, Showing, Leaving, Done };

struct CardSequence {
  // Length of 000_showcard.anim, the moment the card is up in it, and the pause after it.
  static constexpr unsigned long kClip_ms = 1490, kRaised_ms = 480, kPause_ms = 400;
  // He is never kept walking longer than this: then the card is shown from where he stands.
  static constexpr unsigned long kApproachLimit_ms = 9000, kTurnLimit_ms = 700, kClipLimit_ms = 1500;
  static constexpr unsigned long kBeforeWalk_ms = 120, kAfterWalk_ms = 60;
  static constexpr float kShowDistance = 2.4f, kStopDistance = 2.0f;

  CardPhase phase = CardPhase::None;
  int offenderID = -1;
  bool isRed = false;           // a straight red card
  bool isSecondYellow = false;  // yellow first, then the red that follows from it
  unsigned long startedAt_ms = 0, arrivedAt_ms = 0, showStartedAt_ms = 0;
  // 2027.57: a sent-off man is seen leaving the pitch (sentoff.hpp). How long until the picture is
  // closed and he is out of the match (0: he goes as the clip ends), and when that began.
  unsigned long walkOff_ms = 0, leavingAt_ms = 0;
  bool announced = false;

  void Start(int offender, bool red, bool secondYellow, unsigned long now) {
    *this = CardSequence();
    phase = CardPhase::Approaching;
    offenderID = offender;
    isRed = red;
    isSecondYellow = secondYellow && !red;
    startedAt_ms = now;
  }
  void Finish() { phase = CardPhase::Done; }

  bool Active() const {
    return phase == CardPhase::Approaching || phase == CardPhase::Showing || phase == CardPhase::Leaving;
  }
  bool SendsOff() const { return isRed || isSecondYellow; }
  // The moment the card takes effect: with the walk off, when the picture is closed.
  unsigned long EffectiveAt_ms(unsigned long now) const {
    if (phase == CardPhase::Leaving)
      return leavingAt_ms + walkOff_ms;
    const unsigned long shown = std::max(now, showStartedAt_ms + ShowLength_ms());
    return SendsOff() && walkOff_ms ? shown + kBeforeWalk_ms + walkOff_ms : shown;
  }
  // The owner has seen enough: `left` ms until the picture is closed.
  void HurryWalk(unsigned long now, unsigned long left) {
    if (phase == CardPhase::Leaving && now + left < leavingAt_ms + walkOff_ms)
      walkOff_ms = now + left - leavingAt_ms;
  }
  unsigned long ShowLength_ms() const { return kClip_ms * (isSecondYellow ? 2 : 1); }

  // distance / facing (cosine): from the referee to the offender; clipPlaying: he is in the clip.
  void Update(unsigned long now, float distance, float facing, bool clipPlaying) {
    if (phase == CardPhase::Approaching) {
      if (!arrivedAt_ms && (distance <= kShowDistance || now >= startedAt_ms + kApproachLimit_ms))
        arrivedAt_ms = now;
      if (arrivedAt_ms && !ready &&
          (facing > .85f || now >= arrivedAt_ms + kTurnLimit_ms))
        ready = now;
      // The clip starts when the current step ends; without it (no clip) the card is still given.
      if (ready && (clipPlaying || now >= ready + kClipLimit_ms)) {
        phase = CardPhase::Showing;
        showStartedAt_ms = now;
      }
    } else if (phase == CardPhase::Showing && SendsOff() && walkOff_ms) {
      if (now >= showStartedAt_ms + ShowLength_ms() + kBeforeWalk_ms) {
        phase = CardPhase::Leaving;
        leavingAt_ms = now;
      }
    } else if (phase == CardPhase::Leaving) {
      if (now >= leavingAt_ms + walkOff_ms + kAfterWalk_ms)
        phase = CardPhase::Done;
    } else if (phase == CardPhase::Showing &&
               now >= showStartedAt_ms + ShowLength_ms() + kPause_ms) {
      phase = CardPhase::Done;
    }
  }
  bool Arrived() const { return arrivedAt_ms != 0; }
  // The referee asks for the card clip on this tick (twice in a row for a second yellow).
  bool WantsClip(unsigned long now) const {
    if (phase == CardPhase::Approaching)
      return ready != 0;
    return phase == CardPhase::Showing && isSecondYellow && now < showStartedAt_ms + kClip_ms + 200;
  }
  // 0 no card in the hand, 1 yellow, 2 red.
  int CardInHand(unsigned long now) const {
    if (phase != CardPhase::Showing || now >= showStartedAt_ms + ShowLength_ms())
      return 0;
    return isRed || (isSecondYellow && now >= showStartedAt_ms + kClip_ms) ? 2 : 1;
  }
  // True once: the card (for a second yellow the red one) is up - book it and show the banner.
  bool TakeAnnouncement(unsigned long now) {
    if (announced || phase == CardPhase::None)
      return false;
    const unsigned long at = showStartedAt_ms + (isSecondYellow ? kClip_ms : 0) + kRaised_ms;
    if (phase != CardPhase::Done && phase != CardPhase::Leaving &&
        (phase != CardPhase::Showing || now < at))
      return false;
    return announced = true;
  }
  // The restart waits for the card: earliest time the players may be placed for it.
  unsigned long HoldRestart(unsigned long prepareTime, unsigned long now) const {
    // After the walk off the restart is prepared in the dark, before the picture opens.
    if (phase == CardPhase::Done && leavingAt_ms)
      return now;
    return Active() ? std::max(prepareTime, now + 1000) : prepareTime;
  }

private:
  unsigned long ready = 0;
};
}  // namespace ufg
