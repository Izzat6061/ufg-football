// UFG_MODIFIED_NOTICE: UFG Football 2027 referee contact test, 2026-12-18.
// 2027.43: GameplayTuning::JudgeContact - the owner's complaints ("the opponent touches me and the
// foul is mine", "I press and it's a foul") as scenarios, plus the offences that must stay fouls.
#include "onthepitch/gameplaytuning.hpp"
#include <cstdio>
#include <cstdlib>

using GameplayTuning::ContactCall;
using GameplayTuning::ContactFacts;

static int failures = 0;
static void expect(const char* name, const ContactFacts& f, ContactCall want) {
  const ContactCall got = GameplayTuning::JudgeContact(f);
  if (got != want) {
    std::fprintf(stderr, "FAIL: %s (got %d, want %d)\n", name, int(got), int(want));
    failures++;
  }
}

static ContactFacts facts(float tripper, float victim, float behind, bool played, bool tackling,
                          bool hard, float ballDistance = .5f) {
  ContactFacts f;
  f.tripperApproach = tripper;
  f.victimApproach = victim;
  f.fromBehind = behind;
  f.tripperPlayedBall = played;
  f.tackling = tackling;
  f.hardKnock = hard;
  f.victimBallDistance = ballDistance;
  return f;
}

int main() {
  // The 2027.42 diagnostic call (desktop match): carrier and tackler ran into each other head on.
  expect("head-on, carrier runs into the pressing defender", facts(3.77f, 3.52f, -.87f, false, true, true),
         ContactCall::PlayOn);
  expect("carrier dribbles into a defender standing still", facts(.3f, 5.f, -.9f, false, true, true),
         ContactCall::PlayOn);
  expect("pressing defender wins the ball, carrier falls", facts(3.5f, 1.f, .5f, true, true, true),
         ContactCall::PlayOn);
  expect("shoulder to shoulder at the same pace", facts(2.4f, 1.8f, .1f, false, false, false),
         ContactCall::PlayOn);
  expect("defender jogs next to the carrier (no initiative)", facts(2.2f, 1.6f, .2f, false, true, false),
         ContactCall::PlayOn);
  expect("contact away from the ball", facts(6.f, 0.f, .9f, false, false, true, 6.f), ContactCall::PlayOn);
  // Offences that must still be called.
  expect("runs through the carrier's back", facts(4.f, -1.f, .8f, false, false, false), ContactCall::Foul);
  expect("sprints through the back without the ball", facts(6.6f, -2.f, .9f, false, false, true),
         ContactCall::Caution);
  expect("played the ball but went through the man at sprint", facts(6.8f, -1.f, .8f, true, true, true),
         ContactCall::Foul);
  expect("tackle from the side knocks him down without the ball", facts(5.2f, .5f, .1f, false, true, true),
         ContactCall::Foul);
  expect("charge head-on into a stationary carrier", facts(5.6f, .2f, -.8f, false, false, true),
         ContactCall::Foul);
  if (failures) return 1;
  std::printf("PASS: referee contact judgement (initiative, side, ball played) - 11 scenarios\n");
  return 0;
}
