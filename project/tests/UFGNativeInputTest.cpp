// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "hid/touchgamepad.hpp"
#include "../jni/mobile_input_queue.hpp"
#include <cstdio>
#include <cstdlib>
#include <limits>
using namespace blunted;
static void check(bool value, const char* message) {
  if (!value) {
    std::fprintf(stderr, "FAIL: %s\n", message);
    std::exit(1);
  }
}
int main() {
  ufg::MobileInputQueue queue;
  std::array<ufg::MobileInput, 64> batch;
  check(queue.Drain(batch) == 0, "empty bridge drain is safe");
  queue.Push({0, 0, 2, true});
  queue.Push({0, 0, 0, true});
  check(queue.Drain(batch) == 2 && batch[0].mask == 2 && batch[1].mask == 0,
        "bridge preserves fast tap press/release order");
  for (unsigned int i = 0; i < 70; i++)
    queue.Push({0, 0, i, true});
  check(queue.Drain(batch) == 64 && batch[0].mask == 6 && batch[63].mask == 69,
        "bridge overflow keeps the most recent 64 snapshots in order");
  check(queue.Drain(batch) == 0, "drain clears bridge storage");
  TouchGamepad pad;
  pad.SetGameplayMode(true);
  const unsigned int bits[] = {1, 4, 8, 2, 16, 512, 32};
  const e_ButtonFunction commands[] = {e_ButtonFunction_ShortPass, e_ButtonFunction_LongPass,
                                       e_ButtonFunction_HighPass,  e_ButtonFunction_Shot,
                                       e_ButtonFunction_Sprint,    e_ButtonFunction_Pressure,
                                       e_ButtonFunction_Switch};
  for (size_t i = 0; i < 7; i++) {
    pad.Reset();
    pad.SubmitSnapshot(0, 0, bits[i], true);
    pad.Process();
    check(pad.GetButton(commands[i]), "each Canvas action reaches its real native command");
    check(!pad.GetPreviousButtonState(commands[i]), "new action has a rising edge");
    pad.SubmitSnapshot(0, 0, 0, true);
    pad.Process();
    check(!pad.GetButton(commands[i]), "release reaches the engine");
  }
  pad.Reset();
  // 2027.60: the slide has its own bit; a shot never starts one, a slide never shoots.
  pad.SubmitSnapshot(0, 0, 32768, true);
  pad.Process();
  check(pad.GetButton(e_ButtonFunction_Sliding) && !pad.GetButton(e_ButtonFunction_Shot),
        "slide button reaches podkat command and is no shot");
  pad.Reset();
  pad.SubmitSnapshot(0, 0, 2, true);
  pad.Process();
  check(pad.GetButton(e_ButtonFunction_Shot) && !pad.GetButton(e_ButtonFunction_Sliding),
        "shot button is no podkat");
  pad.Reset();
  pad.SubmitSnapshot(.8f, -.6f, 18, true);
  pad.Process();
  check(pad.GetButton(e_ButtonFunction_Sprint) && pad.GetButton(e_ButtonFunction_Shot),
        "sprint and shot held together");
  auto direction = pad.GetDirection();
  check(std::fabs(direction.coords[0] - .8f) < 1e-6 && std::fabs(direction.coords[1] - .6f) < 1e-6,
        "immediate 360 degree joystick and screen Y conversion");
  pad.SubmitSnapshot(.8f, -.6f, 16, true);
  pad.Process();
  check(!pad.GetButton(e_ButtonFunction_Shot) && pad.GetButton(e_ButtonFunction_Sprint),
        "shot release preserves sprint");
  pad.Reset();
  pad.SubmitSnapshot(0, 0, 1, true);
  pad.SubmitSnapshot(0, 0, 0, true);
  pad.Process();
  check(pad.GetButton(e_ButtonFunction_ShortPass),
        "tap ending between simulation ticks is retained");
  pad.Process();
  check(!pad.GetButton(e_ButtonFunction_ShortPass),
        "retained tap expires after one simulation tick");
  pad.SubmitSnapshot(3, 4, 0, true);
  pad.Process();
  direction = pad.GetDirection();
  check(std::fabs(direction.coords[0] * direction.coords[0] +
                  direction.coords[1] * direction.coords[1] - 1.f) < 1e-6,
        "diagonal movement cannot exceed unit speed");
  pad.Reset();
  pad.SubmitSnapshot(.2f, 0, 2, true, .75f);
  pad.SubmitSnapshot(.2f, 0, 0, true, 0);
  pad.Process();
  check(std::fabs(pad.GetActionCharge() - .75f) < 1e-6,
        "quick press-release preserves charged power");
  pad.SubmitSnapshot(std::numeric_limits<float>::quiet_NaN(), 0, 2, true);
  pad.Process();
  check(!pad.GetButton(e_ButtonFunction_Shot), "invalid coordinate never issues an action");
  pad.SubmitSnapshot(0, 0, 16, true);
  pad.Process();
  pad.SetGameplayMode(false);
  pad.Process();
  check(!pad.GetButton(e_ButtonFunction_Sprint), "leaving a match clears held actions");
  pad.SetGameplayMode(true);
  pad.SubmitSnapshot(0, 0, 8 | 2048, true, .8f);
  pad.SubmitSnapshot(0, 0, 0, true);
  pad.Process();
  check(pad.GetButton(e_ButtonFunction_HighPass) && pad.GetActionFlags() == 2048,
        "explicit clearance intent survives a fast release");
  pad.Process();
  pad.SubmitSnapshot(0, 0, 8, true, .6f);
  pad.Process();
  check(pad.GetActionFlags() == 0, "ordinary loft cannot inherit clearance intent");
  pad.SubmitSnapshot(0, 0, 0, true);
  pad.Process();
  pad.SubmitSnapshot(0, 0, 8 | 1024, true, .6f);
  pad.Process();
  check(pad.GetActionFlags() == 1024, "lofted through intent distinct from clearance");
  for (unsigned flags : {16384u, 16384u | 1024u, 4096u, 4096u | 1024u}) {
    pad.Reset();
    pad.SubmitSnapshot(.7f, 0, (flags & 16384 ? 8 : 4) | flags, true, .9f);
    pad.SubmitSnapshot(.7f, 0, 0, true);
    pad.Process();
    check(pad.GetActionFlags() == flags,
          "loft/driven gesture and through identity survive release until native snapshot");
    pad.Process();
    pad.SubmitSnapshot(0, 0, 1, true, .18f);
    pad.Process();
    check(pad.GetActionFlags() == 0, "next tap never inherits an old flick");
  }
  std::puts(
      "PASS: production native mapping, podkat, switch, 360 degree direction, multitouch, fast taps, releases and lifecycle");
}
