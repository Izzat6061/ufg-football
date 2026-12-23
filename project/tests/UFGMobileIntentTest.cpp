// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "onthepitch/mobilecontrol.hpp"
#include <cstdio>
#include <cstdlib>
static void check(bool ok, const char* message) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", message);
    std::exit(1);
  }
}
int main() {
  // 2027.45: the stick's direction decides. A small thumb error (8 degrees) still picks the
  // nearby mate over a far one exactly on the ray, but a mate 26 degrees off the stick no longer
  // beats the far man the player pointed at (owner: "the long pass goes to the one next to me").
  const float nearSmallError = ufg::MobilePassScore(std::cos(.14f), 12, .15f, false);
  check(nearSmallError < ufg::MobilePassScore(1.f, 40, .15f, false),
        "forgive a small thumb aim error toward nearby teammate");
  check(ufg::MobilePassScore(1.f, 40, .15f, false) < ufg::MobilePassScore(std::cos(.45f), 12, .15f, false),
        "far mate exactly on the stick beats a near mate 26 degrees off (tap)");
  check(ufg::MobilePassScore(1.f, 32, .15f, false) < ufg::MobilePassScore(std::cos(.35f), 10, .15f, false),
        "long pass pointed at the far man reaches him without holding");
  const float intended = ufg::MobilePassScore(std::cos(.14f), 12, .15f, false);
  check(intended < ufg::MobilePassScore(-.8f, 9, .15f, false),
        "do not snap backwards against intent");
  check(ufg::MobilePassScore(1.f, 30, 1.f, false) < ufg::MobilePassScore(1.f, 9, 1.f, false),
        "held pass selects farther teammate");
  // 2027.62 "I give a long pass to the far one, why does it go to the one next to him?": with the
  // button held, or a high ball, the near mate loses even when he stands nearer to the thumb.
  for (float far : {28.f, 34.f, 42.f}) {
    check(ufg::MobilePassScore(std::cos(.10f), far, 1.f, false) < ufg::MobilePassScore(1.f, 10, 1.f, false),
          "held: the far man, six degrees further from the thumb");
    for (float charge : {.62f, .8f, 1.f})
      check(ufg::MobilePassScore(std::cos(.10f), far, charge, false, true) < ufg::MobilePassScore(1.f, 10, charge, false, true),
            "a high ball goes over the near man");
  }
  check(ufg::MobilePassScore(1.f, 30, .8f, false, true) < ufg::MobilePassScore(1.f, 60, .8f, false, true),
        "and not to the other side of the ground");
  check(ufg::MobilePassRange(1.f, false, false) > 40.f && ufg::MobilePassRange(.15f, false, false) < 12.f &&
            ufg::MobilePassRange(.62f, false, true) < ufg::MobilePassRange(1.f, false, true),
        "the longer the hold, the further");
  check(ufg::MobileLiftsLongPass(32, 1.f, 1.f, .2f) && !ufg::MobileLiftsLongPass(32, 1.f, .05f, .2f) &&
            !ufg::MobileLiftsLongPass(12, 1.f, 1.f, 0.f) && !ufg::MobileLiftsLongPass(32, .18f, 1.f, 0.f),
        "a long pass is lifted over men in the way; a short one, a tap and a free lane are not");
  // 2027.45 press: no sprint/walk cliff; near a carrier jogging at 5 m/s the presser keeps up.
  check(ufg::MobilePressSpeed(8, 5, 1.5f, 8.3f) == 8.3f, "press sprints from afar");
  check(ufg::MobilePressSpeed(2, 5, 1.5f, 8.3f) > 5.f, "press keeps up with a jogging carrier at 2 m");
  check(ufg::MobilePressSpeed(1.2f, 0, 1.5f, 8.3f) >= 1.5f && ufg::MobilePressSpeed(1.2f, 0, 1.5f, 8.3f) < 2.5f,
        "press eases into a standing carrier");
  {
    float previous = 100;
    bool smooth = true;
    for (float gap = 9.f; gap > 1.f; gap -= .1f) {
      const float v = ufg::MobilePressSpeed(gap, 4, 1.5f, 8.3f);
      if (v > previous + 1e-4f || previous - v > .4f && previous < 100) smooth = false;
      previous = v;
    }
    check(smooth, "press speed falls smoothly as the gap closes");
  }
  check(ufg::MobileShotPower(0) >= .48f, "tap shot has useful power floor");
  check(ufg::MobileShotPower(.3f) < ufg::MobileShotPower(.8f), "hold produces stronger shot");
  check(ufg::MobileShotPower(2) < 1.f && ufg::MobileShotPower(-1) >= .48f, "power remains bounded");
  check(ufg::MobileLaneThreat(.5f, 0, 25) > .99f, "defender on passing lane is dangerous");
  check(ufg::MobileLaneThreat(.5f, 4, 25) == 0, "open lane is preferred");
  check(ufg::MobileLaneThreat(-.2f, 0, 25) == 0 && ufg::MobileLaneThreat(1.2f, 0, 25) == 0,
        "opponents outside segment ignored");
  // 2027.31: time-based interception. A 15 m pass along +x at ground-pass speed.
  {
    const float v = ufg::MobileGroundPassSpeed(15);
    check(v > 12 && v < 16, "a 15 m ground pass travels at 12-16 m/s");
    check(ufg::MobileInterceptThreat(15, 0, 7, 1.5f, 0, 0, v) > .99f,
          "a man 1.5 m off the middle of the lane cuts it out");
    check(ufg::MobileInterceptThreat(15, 0, 7, 7, 0, 0, v) < .01f,
          "a man 7 m off the lane cannot get there");
    check(ufg::MobileInterceptThreat(15, 0, -4, 0, 0, 0, v) < .01f, "a man behind the passer is no threat");
    check(ufg::MobileInterceptThreat(15, 0, 7, 4, 0, -6, v) > ufg::MobileInterceptThreat(15, 0, 7, 4, 0, 6, v),
          "running into the lane is more dangerous than running away from it");
    check(ufg::MobileInterceptThreat(15, 0, 7, 3, 0, 0, 22) < ufg::MobileInterceptThreat(15, 0, 7, 3, 0, 0, 9),
          "a firmer pass beats a man a slow one would not");
    // The receiver choice: the stick points at a mate with a man in the lane; a mate 40 degrees
    // away is free. The free one must win.
    const float blocked = ufg::MobilePassScore(1.f, 12, .15f, false) +
                          ufg::MobileInterceptThreat(12, 0, 6, .8f, 0, 0, ufg::MobileGroundPassSpeed(12)) * 2.4f;
    const float open = ufg::MobilePassScore(std::cos(.70f), 12, .15f, false);
    check(open < blocked, "an open mate 40 degrees off beats a blocked pass at the stick");
  }
  check(!ufg::MobileSwitchPresser(18, 3, true, 6000),
        "press keeps a normally reachable selected defender");
  check(!ufg::MobileSwitchPresser(3, 2.9f, false),
        "held pressure does not jitter between neighbors");
  check(!ufg::MobileSwitchPresser(12, 5, false, 9000),
        "held pressure never changes selected defender");
  check(!ufg::MobileSwitchPresser(25, 3, true, 5000) && ufg::MobileSwitchPresser(25, 3, true, 5001),
        "manual switch is protected for five seconds; rescue afterward");
  check(
      !ufg::MobileSwitchPresser(20, 3, true, 6000) && !ufg::MobileSwitchPresser(25, 6, true, 6000),
      "rescue distance boundaries");
  std::puts(
      "PASS: inaccurate aim, forward teammate intent, held-pass distance, useful tap shot and bounded charge");
}
